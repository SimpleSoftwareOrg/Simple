#include "systems/money/pos/view_categories/tests/view_categories_data_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

enum { VC_DATA_CLEAN_BYTES = 256 };

static core_str_t view_categories_kit_identity_clean(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

pos_answered_categories vc_data_answered(uint16_t tool, uint8_t outcome, uint64_t conn) {
    pos_answered_categories answered = vc_answered(tool, outcome);
    answered.call.ticket.conn = conn;
    return answered;
}

static bool view_categories_kit_unpack(const unsigned char *payload, uint32_t bytes, vc_data_reply *reply) {
    memset(reply, 0, sizeof *reply);
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&reply->fixed, payload, sizeof reply->fixed);
    if (reply->fixed.bytes != bytes - CALL_REPLY_BYTES || reply->fixed.bytes > sizeof reply->tail) return false;
    if (reply->fixed.bytes > 0u) memcpy(reply->tail, payload + CALL_REPLY_BYTES, reply->fixed.bytes);
    return true;
}

static bool view_categories_kit_tail_len(const char *tail, uint32_t *length) {
    uint32_t used = 0u;
    if (tail == NULL) {
        *length = 0u;
        return true;
    }
    while (tail[used] != '\0') {
        if (used == VC_TAIL_MAX) return false;
        used++;
    }
    *length = used;
    return true;
}

bool vc_data_call(const pos_answered_categories *answered, const char *tail, vc_data_reply *reply) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t tail_bytes = 0u;
    if (!view_categories_kit_tail_len(tail, &tail_bytes)) return false;
    if (vc_deliver(answered, (const unsigned char *)tail, tail_bytes) != EVTEST_OK) return false;
    if (evtest_output_count(&vc_kit()->bench) != 1u) return false;
    if (!evtest_output(&vc_kit()->bench, 0, &head, &payload) || head.kind != POS_CALL_REPLY) return false;
    return view_categories_kit_unpack(payload, head.len, reply);
}

bool vc_data_direct_call(const vc_direct_input *input, vc_data_reply *reply) {
    const vc_direct_run *run = vc_direct(input);
    if (run->reserves != 1u || run->commits != 1u || run->reserved_kind != POS_CALL_REPLY) return false;
    return view_categories_kit_unpack(run->bytes, run->reserved_bytes, reply);
}

bool vc_data_open_list(vc_data_reply *reply) {
    pos_answered_categories answered = vc_data_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ, VC_PAGE_CONN);
    rows_place found = {0};
    if (!vc_data_call(&answered, NULL, reply)) return false;
    if (reply->fixed.conn != VC_PAGE_CONN || reply->fixed.overflow != 0u || reply->fixed.is_error != 0u) return false;
    if (!rows_data_open(&reply->data, reply->tail, reply->fixed.bytes, &view_categories_list_table)) return false;
    return !rows_data_unnamed(&reply->data, &found) && !rows_data_idless(&reply->data, &found);
}

uint32_t vc_data_row_count(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place)) count++;
    return count;
}

core_str_t vc_data_cell(const rows_data *data, rows_place place, const char *name, char digits[ROWS_DIGITS_BYTES]) {
    return rows_data_text(data, place, core_str_from_cstr(name), digits);
}

bool vc_data_has_cell(const rows_data *data, rows_place place, const char *name) {
    char digits[ROWS_DIGITS_BYTES];
    return vc_data_cell(data, place, name, digits).ptr != NULL;
}

bool vc_data_cell_eq(const rows_data *data, rows_place place, const char *name, const char *expected) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t value = vc_data_cell(data, place, name, digits);
    return value.ptr != NULL && core_str_eq(value, core_str_from_cstr(expected));
}

bool vc_data_find_id(const rows_data *data, const char *wanted, rows_place *found) {
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        if (!vc_data_cell_eq(data, place, "id", wanted)) continue;
        *found = place;
        return true;
    }
    return false;
}

bool vc_data_has_bytes(const unsigned char *haystack, uint32_t length, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || needle_len > length) return false;
    for (uint32_t offset = 0; offset + needle_len <= length; offset++) {
        if (memcmp(haystack + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

bool vc_data_has_u32_le(const unsigned char *haystack, uint32_t length, uint32_t value) {
    unsigned char encoded[4];
    memcpy(encoded, &value, sizeof encoded);
    for (uint32_t offset = 0; offset + 4u <= length; offset++) {
        if (memcmp(haystack + offset, encoded, 4u) == 0) return true;
    }
    return false;
}

bool vc_data_write_row_json(const rows_data *data, rows_place place, core_buf_t *buffer) {
    static char clean_space[VC_DATA_CLEAN_BYTES];
    json_writer_t writer;
    rows_words words = {.place = clean_space,
                        .capacity = sizeof clean_space,
                        .shown = view_categories_kit_identity_clean,
                        .broken = core_str_from_cstr("BROKEN")};
    if (!json_w_init(&writer, buffer)) return false;
    return rows_data_write(data, place, &words, &writer) && json_w_done(&writer);
}

bool vc_data_parse_json(core_str_t json, core_arena_t *arena, const json_value_t **root) {
    size_t error_offset = 0;
    return json_parse(arena, json, NULL, (json_output_t){root, &error_offset}) == JSON_OK && json_type(*root) == JSON_OBJECT;
}
