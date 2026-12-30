#include <string.h>
#include "lib/base/core/hex.h"
#include "lib/base/core/units.h"
#include "lib/view/rows/rows.h"

#include "systems/inbox/mail/inbox_setup/src/inbox_setup_internal.h"

bool inbox_setup_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0;
    for (size_t index = 0; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool inbox_setup_narrow_u8(uint64_t value, uint8_t *target) {
    if (value > UINT8_MAX || target == NULL) return false;
    memcpy(target, &value, sizeof *target);
    return true;
}

bool inbox_setup_narrow_u16(uint64_t value, uint16_t *target) {
    if (value > UINT16_MAX || target == NULL) return false;
    memcpy(target, &value, sizeof *target);
    return true;
}

bool inbox_setup_narrow_u32(uint64_t value, uint32_t *target) {
    if (value > UINT32_MAX || target == NULL) return false;
    memcpy(target, &value, sizeof *target);
    return true;
}

bool inbox_setup_parse_hex(core_str_t text, uint8_t *target, size_t byte_count) {
    return core_hex_read(target, text, byte_count) && !inbox_setup_all_zero(target, byte_count);
}

bool inbox_setup_read_hex_req(const inbox_setup_run *run, const char *name, uint8_t *target, size_t count) {
    args_field field = {.name = name, .missing = "bad", .wrong = "bad"};
    core_str_t value = {NULL, 0};
    if (args_string(run->reader, &field, &value) != ARGS_GIVEN) return false;
    return inbox_setup_parse_hex(value, target, count);
}

bool inbox_setup_read_hex_opt(const inbox_setup_run *run, const char *name, inbox_setup_hex_opt *target) {
    args_field field = {.name = name, .missing = NULL, .wrong = "bad"};
    core_str_t value = {NULL, 0};
    args_rc res = args_string(run->reader, &field, &value);
    target->given = false;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN) return false;
    target->given = true;
    return inbox_setup_parse_hex(value, target->bytes, target->count);
}

bool inbox_setup_read_u64_req(const inbox_setup_run *run, const char *name, uint64_t *target) {
    args_field field = {.name = name, .missing = "bad", .wrong = "bad", .low = 0, .high = INT64_MAX};
    return args_u64(run->reader, &field, target) == ARGS_GIVEN;
}

bool inbox_setup_read_u64_opt(const inbox_setup_run *run, const char *name, uint64_t *target, bool *given) {
    args_field field = {.name = name, .missing = NULL, .wrong = "bad", .low = 0, .high = INT64_MAX};
    args_rc res = args_u64(run->reader, &field, target);
    *given = false;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN) return false;
    *given = true;
    return true;
}

bool inbox_setup_keys_ok(inbox_setup_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_NONE};
    args_known(run->reader, &keys);
    if (!args_failing(run->reader)) return true;
    inbox_setup_reply(run, "Invalid: unknown or duplicate argument.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
    return false;
}

void inbox_setup_writer_init(inbox_setup_writer *writer, char *buf, uint32_t cap) {
    writer->bytes = buf;
    writer->cap = cap;
    writer->used = 0U;
    writer->overflow = false;
    memset(writer->reserved, 0, sizeof writer->reserved);
}

static void inbox_setup_put_bytes(inbox_setup_writer *writer, const void *data, size_t len) {
    uint32_t len_u32 = 0;
    if (writer->overflow || len == 0U) return;
    if (!inbox_setup_narrow_u32(len, &len_u32) || len_u32 > writer->cap - writer->used) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->bytes + writer->used, data, len_u32);
    writer->used += len_u32;
}

void inbox_setup_put_cstr(inbox_setup_writer *writer, const char *text) {
    if (text != NULL) inbox_setup_put_bytes(writer, text, strlen(text));
}

void inbox_setup_put_u64(inbox_setup_writer *writer, uint64_t value) {
    static const char decimal[] = "0123456789";
    char digits[20];
    size_t pos = sizeof digits;
    if (value == 0U) {
        inbox_setup_put_bytes(writer, "0", 1U);
        return;
    }
    while (value > 0U && pos > 0U) {
        pos -= 1U;
        digits[pos] = decimal[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
    }
    inbox_setup_put_bytes(writer, digits + pos, sizeof digits - pos);
}

void inbox_setup_put_hex(inbox_setup_writer *writer, const uint8_t *bytes, size_t count) {
    char pair[2];
    for (size_t index = 0; index < count; index++) {
        core_hex_write(pair, &bytes[index], 1U);
        inbox_setup_put_bytes(writer, pair, sizeof pair);
    }
}

static unsigned char *inbox_setup_call_tail(const inbox_setup_run *run, const call_reply *call, uint32_t len) {
    static const unsigned char head[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL};
    enum { FLAT_HEAD_BYTES = sizeof head + sizeof(uint16_t) };
    call_reply fixed = *call;
    unsigned char *tail;
    uint16_t len16 = 0;
    if (len > CALL_REPLY_MAX - FLAT_HEAD_BYTES) return NULL;
    memcpy(&len16, &len, sizeof len16);
    fixed.bytes = len + FLAT_HEAD_BYTES;
    tail = inbox_setup_emit_call_reply(run->out, &fixed, len + FLAT_HEAD_BYTES);
    if (tail == NULL) return NULL;
    memcpy(tail, head, sizeof head);
    memcpy(tail + sizeof head, &len16, sizeof len16);
    return tail + FLAT_HEAD_BYTES;
}

void inbox_setup_reply(const inbox_setup_run *run, const char *text, uint8_t is_error, uint8_t audit_outcome) {
    uint32_t len = 0;
    call_reply fixed;
    unsigned char *tail;
    run->viewed->outcome = audit_outcome;
    if (!inbox_setup_narrow_u32(strlen(text), &len)) return;
    fixed = (call_reply){.conn = run->call->ticket.conn, .is_error = is_error, .overflow = 0U,
                         .rows = is_error == 0U ? 1U : 0U};
    tail = inbox_setup_call_tail(run, &fixed, len);
    if (tail == NULL) return;
    if (len > 0U) memcpy(tail, text, len);
    ev_commit(run->out);
}
