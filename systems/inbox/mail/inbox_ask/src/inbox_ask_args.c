#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/inbox/mail/inbox_ask/src/inbox_ask_internal.h"

static const char *const inbox_ask_blob_names[] = {"hash", "bytes"};
static const args_keys inbox_ask_blob_keys = {.names = inbox_ask_blob_names, .count = 2,
                                              .echo = ARGS_ECHO_NONE};
static const args_field inbox_ask_blob_field = {.name = "text_blob", .missing = "bad", .wrong = "bad"};
static const args_field inbox_ask_offset_field = {.name = "offset", .missing = NULL, .wrong = "bad",
                                                  .low = 0, .high = MAIL_INBOX_OFFSET_MAX};

bool inbox_ask_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0;
    for (size_t index = 0; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool inbox_ask_narrow_u16(uint64_t value, uint16_t *out) {
    if (value > UINT16_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool inbox_ask_narrow_u32(uint64_t value, uint32_t *out) {
    if (value > UINT32_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool inbox_ask_hex_nibble(uint8_t byte, uint8_t *result) {
    static const char digits[] = "0123456789abcdef";
    for (uint8_t value = 0; value < 16U; value++) {
        if (byte == (uint8_t)digits[value]) {
            *result = value;
            return true;
        }
    }
    return false;
}

bool inbox_ask_parse_hex(core_str_t text, uint8_t *result, size_t byte_count) {
    if (text.ptr == NULL || text.len != byte_count * 2U) return false;
    for (size_t index = 0; index < byte_count; index++) {
        uint8_t high = 0;
        uint8_t low = 0;
        uint8_t first = 0;
        uint8_t second = 0;
        uint32_t combined;
        memcpy(&first, text.ptr + index * 2U, 1U);
        memcpy(&second, text.ptr + index * 2U + 1U, 1U);
        if (!inbox_ask_hex_nibble(first, &high) || !inbox_ask_hex_nibble(second, &low)) return false;
        combined = ((uint32_t)high << 4U) | (uint32_t)low;
        if (combined > UINT8_MAX) return false;
        memcpy(&result[index], &combined, 1U);
    }
    return !inbox_ask_all_zero(result, byte_count);
}

bool inbox_ask_read_hex_req(const inbox_ask_run *run, const char *name, uint8_t *result, size_t byte_count) {
    args_field field = {.name = name, .missing = "bad", .wrong = "bad"};
    core_str_t value = {NULL, 0};
    if (args_string(run->reader, &field, &value) != ARGS_GIVEN) return false;
    return inbox_ask_parse_hex(value, result, byte_count);
}

bool inbox_ask_read_hex_opt(const inbox_ask_run *run, const char *name, inbox_ask_hex_opt *target) {
    args_field field = {.name = name, .missing = NULL, .wrong = "bad"};
    core_str_t value = {NULL, 0};
    args_rc res = args_string(run->reader, &field, &value);
    target->given = false;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN) return false;
    target->given = true;
    return inbox_ask_parse_hex(value, target->bytes, target->count);
}

bool inbox_ask_read_blob(const inbox_ask_run *run, inbox_ask_blob_ref *target) {
    const json_value_t *blob = NULL;
    core_str_t hash_str = {NULL, 0};
    uint64_t size = 0;
    if (args_value(run->reader, "text") != NULL) return false;
    if (args_presence(run->reader, &inbox_ask_blob_field, &blob) != ARGS_GIVEN) return false;
    if (json_type(blob) != JSON_OBJECT) return false;
    if (!args_known_in(run->reader, blob, &inbox_ask_blob_keys, (core_str_t){NULL, 0})) return false;
    if (!json_get_str(json_obj_get(blob, core_str_from_cstr("hash")), &hash_str)) return false;
    if (!inbox_ask_parse_hex(hash_str, target->hash, MAIL_HASH_BYTES)) return false;
    if (!json_get_u64(json_obj_get(blob, core_str_from_cstr("bytes")), &size)) return false;
    return size <= MAIL_TEXT_BYTES_MAX && inbox_ask_narrow_u32(size, &target->bytes);
}

bool inbox_ask_read_offset(const inbox_ask_run *run, uint32_t *out) {
    uint64_t value = 0;
    args_rc res = args_u64(run->reader, &inbox_ask_offset_field, &value);
    *out = 0U;
    if (res == ARGS_ABSENT) return true;
    if (res != ARGS_GIVEN) return false;
    return inbox_ask_narrow_u32(value, out);
}

void inbox_ask_set_outcome(inbox_ask_run *run, uint8_t ans_outcome, uint8_t audit_outcome, uint8_t reason) {
    run->answer->outcome = ans_outcome;
    run->answer->reply_reason = reason;
    run->viewed->outcome = audit_outcome;
}

bool inbox_ask_keys_ok(inbox_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_NONE};
    args_known(run->reader, &keys);
    if (!args_failing(run->reader)) return true;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
    return false;
}

bool inbox_ask_check_thread(inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    inbox_view_verdict_query query = {.messages = run->messages, .access = run->access, .caller = &run->caller,
                                      .thread_id = thread_id, .now_utc = run->now_utc};
    uint8_t verdict = inbox_view_thread_verdict_at(&query);
    memcpy(run->viewed->thread_id, thread_id, MAIL_ID_BYTES);
    memcpy(run->answer->thread_id, thread_id, MAIL_ID_BYTES);
    if (verdict == INBOX_VIEW_VISIBLE_ALLOWED) return true;
    inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_NOT_FOUND,
                          verdict == INBOX_VIEW_VISIBLE_REFUSED ? MAIL_INBOX_AUDIT_REFUSED
                                                                : MAIL_INBOX_AUDIT_NOT_FOUND,
                          0U);
    return false;
}
