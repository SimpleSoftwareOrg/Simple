#include <string.h>
#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/view/rows/rows.h"

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/inbox/mail/mail_link/src/mail_link_internal.h"

enum { SECOND_BYTE_CONTROL_LIMIT = 0xA0 };

bool mail_link_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0;
    for (size_t index = 0; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool mail_link_narrow_u32(uint64_t value, uint32_t *target) {
    if (value > UINT32_MAX || target == NULL) return false;
    memcpy(target, &value, sizeof *target);
    return true;
}

bool mail_link_parse_hex(core_str_t text, uint8_t *target, size_t byte_count) {
    return core_hex_read(target, text, byte_count) && !mail_link_all_zero(target, byte_count);
}

bool mail_link_read_hex_req(const mail_link_run *run, const char *name, uint8_t *target, size_t count) {
    args_field field = {.name = name, .missing = "bad", .wrong = "bad"};
    core_str_t value = {NULL, 0};
    if (args_string(run->reader, &field, &value) != ARGS_GIVEN) return false;
    return mail_link_parse_hex(value, target, count);
}

bool mail_link_read_u64_req(const mail_link_run *run, const char *name, uint64_t *target) {
    args_field field = {.name = name, .missing = "bad", .wrong = "bad", .low = 0, .high = INT64_MAX};
    return args_u64(run->reader, &field, target) == ARGS_GIVEN;
}

static bool mail_link_utf8_step_ok(const unsigned char *bytes, size_t remain, size_t *step, bool *has_ink) {
    size_t width = json_utf8_seq_len(bytes, remain);
    if (width == 0U || core_ascii_control(bytes[0])) return false;
    if (width == UTF8_MULTIBYTE_MIN_LENGTH && bytes[0] == UTF8_TWO_BYTE_LEAD_FIRST && bytes[1] < SECOND_BYTE_CONTROL_LIMIT) return false;
    if (bytes[0] != ' ') *has_ink = true;
    *step = width;
    return true;
}

bool mail_link_read_reason(const mail_link_run *run) {
    args_field field = {.name = "reason", .missing = "bad", .wrong = "bad"};
    core_str_t value = {NULL, 0};
    size_t pos = 0U;
    bool has_ink = false;
    if (args_string(run->reader, &field, &value) != ARGS_GIVEN) return false;
    if (value.ptr == NULL || value.len < 1U || value.len > MAIL_LINK_REASON_MAX) return false;
    while (pos < value.len) {
        size_t step = 0U;
        if (!mail_link_utf8_step_ok((const unsigned char *)value.ptr + pos, value.len - pos, &step, &has_ink)) {
            return false;
        }
        pos += step;
    }
    return has_ink;
}

bool mail_link_keys_ok(mail_link_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_NONE};
    args_known(run->reader, &keys);
    if (!args_failing(run->reader)) return true;
    mail_link_reply(run, "Invalid: unknown or duplicate argument.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
    return false;
}

void mail_link_writer_init(mail_link_writer *writer, char *buf, uint32_t cap) {
    writer->bytes = buf;
    writer->cap = cap;
    writer->used = 0U;
    writer->overflow = false;
    memset(writer->reserved, 0, sizeof writer->reserved);
}

static void mail_link_put_bytes(mail_link_writer *writer, const void *data, size_t len) {
    uint32_t len_u32 = 0;
    if (writer->overflow || len == 0U) return;
    if (!mail_link_narrow_u32(len, &len_u32) || len_u32 > writer->cap - writer->used) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->bytes + writer->used, data, len_u32);
    writer->used += len_u32;
}

void mail_link_put_cstr(mail_link_writer *writer, const char *text) {
    if (text != NULL) mail_link_put_bytes(writer, text, strlen(text));
}

void mail_link_put_u64(mail_link_writer *writer, uint64_t value) {
    static const char decimal[] = "0123456789";
    char digits[20];
    size_t pos = sizeof digits;
    if (value == 0U) {
        mail_link_put_bytes(writer, "0", 1U);
        return;
    }
    while (value > 0U && pos > 0U) {
        pos -= 1U;
        digits[pos] = decimal[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
    }
    mail_link_put_bytes(writer, digits + pos, sizeof digits - pos);
}

void mail_link_put_hex(mail_link_writer *writer, const uint8_t *bytes, size_t count) {
    char pair[2];
    for (size_t index = 0; index < count; index++) {
        core_hex_write(pair, &bytes[index], 1U);
        mail_link_put_bytes(writer, pair, sizeof pair);
    }
}

static unsigned char *mail_link_call_tail(const mail_link_run *run, const call_reply *call, uint32_t len) {
    static const unsigned char head[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL};
    enum { FLAT_HEAD_BYTES = sizeof head + sizeof(uint16_t) };
    call_reply fixed = *call;
    unsigned char *tail;
    uint16_t len16 = 0;
    if (len > CALL_REPLY_MAX - FLAT_HEAD_BYTES) return NULL;
    memcpy(&len16, &len, sizeof len16);
    fixed.bytes = len + FLAT_HEAD_BYTES;
    tail = mail_link_emit_call_reply(run->out, &fixed, len + FLAT_HEAD_BYTES);
    if (tail == NULL) return NULL;
    memcpy(tail, head, sizeof head);
    memcpy(tail + sizeof head, &len16, sizeof len16);
    return tail + FLAT_HEAD_BYTES;
}

void mail_link_reply(const mail_link_run *run, const char *text, uint8_t is_error, uint8_t audit_outcome) {
    uint32_t len = 0;
    call_reply fixed;
    unsigned char *tail;
    run->viewed->outcome = audit_outcome;
    if (!mail_link_narrow_u32(strlen(text), &len)) return;
    fixed = (call_reply){.conn = run->call->ticket.conn, .is_error = is_error, .overflow = 0U,
                         .rows = is_error == 0U ? 1U : 0U};
    tail = mail_link_call_tail(run, &fixed, len);
    if (tail == NULL) return;
    if (len > 0U) memcpy(tail, text, len);
    ev_commit(run->out);
}
