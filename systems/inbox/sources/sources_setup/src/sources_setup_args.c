#include <string.h>
#include "lib/view/rows/rows.h"

#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"

bool sources_setup_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0;
    for (size_t index = 0; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool sources_setup_narrow_u8(uint64_t value, uint8_t *target) {
    if (value > UINT8_MAX || target == NULL) return false;
    memcpy(target, &value, sizeof *target);
    return true;
}

bool sources_setup_narrow_u16(uint64_t value, uint16_t *target) {
    if (value > UINT16_MAX || target == NULL) return false;
    memcpy(target, &value, sizeof *target);
    return true;
}

bool sources_setup_narrow_u32(uint64_t value, uint32_t *target) {
    if (value > UINT32_MAX || target == NULL) return false;
    memcpy(target, &value, sizeof *target);
    return true;
}

static bool sources_setup_hex_nibble(uint8_t byte, uint8_t *target) {
    static const char digits[] = "0123456789abcdef";
    for (uint8_t value = 0; value < 16U; value++) {
        if (byte == (uint8_t)digits[value]) {
            *target = value;
            return true;
        }
    }
    return false;
}

bool sources_setup_parse_hex(core_str_t text, uint8_t *target, size_t byte_count) {
    if (text.ptr == NULL || text.len != byte_count * 2U) return false;
    for (size_t index = 0; index < byte_count; index++) {
        uint8_t high = 0;
        uint8_t low = 0;
        uint8_t first = 0;
        uint8_t second = 0;
        uint32_t combined;
        memcpy(&first, text.ptr + index * 2U, 1U);
        memcpy(&second, text.ptr + index * 2U + 1U, 1U);
        if (!sources_setup_hex_nibble(first, &high) || !sources_setup_hex_nibble(second, &low)) return false;
        combined = ((uint32_t)high << 4U) | (uint32_t)low;
        if (combined > UINT8_MAX) return false;
        memcpy(&target[index], &combined, 1U);
    }
    return !sources_setup_all_zero(target, byte_count);
}

bool sources_setup_read_hex_req(const sources_setup_run *run, const char *name, uint8_t *target, size_t count) {
    args_field field = {.name = name, .missing = "bad", .wrong = "bad"};
    core_str_t value = {NULL, 0};
    if (args_string(run->reader, &field, &value) != ARGS_GIVEN) return false;
    return sources_setup_parse_hex(value, target, count);
}

bool sources_setup_read_u64_opt(const sources_setup_run *run, const char *name, uint64_t *target, bool *given) {
    args_field field = {.name = name, .missing = NULL, .wrong = "bad", .low = 0, .high = INT64_MAX};
    args_rc res = args_u64(run->reader, &field, target);
    *given = false;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN) return false;
    *given = true;
    return true;
}

bool sources_setup_read_bool_opt(const sources_setup_run *run, const char *name, bool *value, bool *given) {
    args_field field = {.name = name, .missing = NULL, .wrong = "bad"};
    args_rc res = args_bool(run->reader, &field, value);
    *given = false;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN) return false;
    *given = true;
    return true;
}

bool sources_setup_read_source(const sources_setup_run *run, uint8_t *source_id) {
    args_field field = {.name = "source", .missing = "bad", .wrong = "bad"};
    core_str_t word = {NULL, 0};
    if (args_string(run->reader, &field, &word) != ARGS_GIVEN) return false;
    if (core_str_eq(word, core_str_from_cstr("telegram"))) *source_id = SOURCES_SETUP_SRC_TELEGRAM;
    else if (core_str_eq(word, core_str_from_cstr("reviews"))) *source_id = SOURCES_SETUP_SRC_REVIEWS;
    else if (core_str_eq(word, core_str_from_cstr("hooks"))) *source_id = SOURCES_SETUP_SRC_HOOKS;
    else if (core_str_eq(word, core_str_from_cstr("submit"))) *source_id = SOURCES_SETUP_SRC_SUBMIT;
    else return false;
    return true;
}

static bool sources_setup_site_byte_ok(uint8_t byte) {
    if (byte >= 'a' && byte <= 'z') return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '_' || byte == '-';
}

bool sources_setup_site_valid(const uint8_t *name, size_t len) {
    if (name == NULL || len == 0U || len > SOURCES_SUBMIT_SITE_NAME_MAX) return false;
    for (size_t index = 0; index < len; index++) {
        if (!sources_setup_site_byte_ok(name[index])) return false;
    }
    return true;
}

bool sources_setup_keys_ok(sources_setup_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_NONE};
    args_known(run->reader, &keys);
    if (!args_failing(run->reader)) return true;
    sources_setup_reply(run, "Invalid: unknown or duplicate argument.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
    return false;
}

void sources_setup_writer_init(sources_setup_writer *writer, char *buf, uint32_t cap) {
    writer->bytes = buf;
    writer->cap = cap;
    writer->used = 0U;
    writer->overflow = false;
    memset(writer->reserved, 0, sizeof writer->reserved);
}

static void sources_setup_put_bytes(sources_setup_writer *writer, const void *data, size_t len) {
    uint32_t len_u32 = 0;
    if (writer->overflow || len == 0U) return;
    if (!sources_setup_narrow_u32(len, &len_u32) || len_u32 > writer->cap - writer->used) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->bytes + writer->used, data, len_u32);
    writer->used += len_u32;
}

void sources_setup_put_cstr(sources_setup_writer *writer, const char *text) {
    if (text != NULL) sources_setup_put_bytes(writer, text, strlen(text));
}

void sources_setup_put_u64(sources_setup_writer *writer, uint64_t value) {
    static const char decimal[] = "0123456789";
    char digits[20];
    size_t pos = sizeof digits;
    if (value == 0U) {
        sources_setup_put_bytes(writer, "0", 1U);
        return;
    }
    while (value > 0U && pos > 0U) {
        pos -= 1U;
        digits[pos] = decimal[value % 10U];
        value /= 10U;
    }
    sources_setup_put_bytes(writer, digits + pos, sizeof digits - pos);
}

static unsigned char *sources_setup_call_tail(const sources_setup_run *run, const call_reply *call, uint32_t len) {
    static const unsigned char head[4] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL};
    call_reply fixed = *call;
    unsigned char *tail;
    uint16_t len16 = 0;
    if (len > CALL_REPLY_MAX - 6U) return NULL;
    memcpy(&len16, &len, sizeof len16);
    fixed.bytes = len + 6U;
    tail = sources_setup_emit_call_reply(run->out, &fixed, len + 6U);
    if (tail == NULL) return NULL;
    memcpy(tail, head, sizeof head);
    memcpy(tail + 4, &len16, sizeof len16);
    return tail + 6U;
}

void sources_setup_reply(sources_setup_run *run, const char *text, uint8_t is_error, uint8_t audit_outcome) {
    uint32_t len = 0;
    call_reply fixed;
    unsigned char *tail;
    run->replied = true;
    run->viewed->outcome = audit_outcome;
    if (!sources_setup_narrow_u32(strlen(text), &len)) return;
    fixed = (call_reply){.conn = run->call->ticket.conn, .is_error = is_error, .overflow = 0U,
                         .rows = is_error == 0U ? 1U : 0U};
    tail = sources_setup_call_tail(run, &fixed, len);
    if (tail == NULL) return;
    if (len > 0U) memcpy(tail, text, len);
    ev_commit(run->out);
}
