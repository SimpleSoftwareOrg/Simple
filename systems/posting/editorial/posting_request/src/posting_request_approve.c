#include <string.h>

#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_request/posting_request.h"

static const char *const APPROVE_NAMES[] = {"post_id", "content_hash"};
static const char *const PERIOD_NAMES[] = {"from_utc", "to_utc", "items"};
static const char *const PAIR_NAMES[] = {"post_id", "content_hash"};

static const args_keys APPROVE_KEYS = {.names = APPROVE_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};
static const args_keys PERIOD_KEYS = {.names = PERIOD_NAMES, .count = 3, .echo = ARGS_ECHO_NONE};
static const args_keys PAIR_KEYS = {.names = PAIR_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field HASH_FIELD = {.name = "content_hash", .missing = "bad", .wrong = "bad"};
static const args_field FROM_FIELD = {.name = "from_utc", .missing = "bad", .wrong = "bad",
                                      .low = INT64_MIN, .high = INT64_MAX};
static const args_field TO_FIELD = {.name = "to_utc", .missing = "bad", .wrong = "bad",
                                    .low = INT64_MIN, .high = INT64_MAX};
static const args_field ITEMS_FIELD = {.name = "items", .missing = "bad", .wrong = "bad"};

bool posting_request_read_pair(args_reader *reader, posting_request_pair *pair) {
    core_str_t post_raw = {NULL, 0};
    core_str_t hash_raw = {NULL, 0};
    return args_known(reader, &APPROVE_KEYS) && args_string(reader, &POST_ID_FIELD, &post_raw) == ARGS_GIVEN &&
           args_string(reader, &HASH_FIELD, &hash_raw) == ARGS_GIVEN &&
           posting_fields_parse_hex(post_raw, pair->post_id, EDITORIAL_ID_BYTES) &&
           posting_fields_parse_hex(hash_raw, pair->content_hash, EDITORIAL_HASH_BYTES);
}

bool posting_request_has_post(const posting_request_pair *pairs, size_t count, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < count; idx++) {
        if (memcmp(pairs[idx].post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool parse_one_pair(args_reader *reader, const json_value_t *item, posting_request_pair *pairs, size_t index) {
    core_str_t post_raw = {NULL, 0};
    core_str_t hash_raw = {NULL, 0};
    posting_request_pair *dst = &pairs[index];
    if (json_type(item) != JSON_OBJECT || !args_known_in(reader, item, &PAIR_KEYS, (core_str_t){NULL, 0})) {
        return false;
    }
    if (!json_get_str(json_obj_get(item, core_str_from_cstr("post_id")), &post_raw) ||
        !json_get_str(json_obj_get(item, core_str_from_cstr("content_hash")), &hash_raw)) {
        return false;
    }
    if (!posting_fields_parse_hex(post_raw, dst->post_id, EDITORIAL_ID_BYTES) ||
        !posting_fields_parse_hex(hash_raw, dst->content_hash, EDITORIAL_HASH_BYTES)) {
        return false;
    }
    return !posting_request_has_post(pairs, index, dst->post_id);
}

static bool parse_period_items(args_reader *reader, posting_request_pair *pairs, size_t *out_count, uint8_t *out_reason) {
    const json_value_t *items = NULL;
    size_t count;
    if (args_presence(reader, &ITEMS_FIELD, &items) != ARGS_GIVEN || json_type(items) != JSON_ARRAY) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    count = json_len(items);
    if (count > POSTING_APPROVE_PERIOD_MAX) { *out_reason = POSTING_REASON_TOO_MANY_PAIRS; return false; }
    for (size_t idx = 0; idx < count; idx++) {
        if (!parse_one_pair(reader, json_at(items, idx), pairs, idx)) { *out_reason = POSTING_REASON_BAD_ARGS; return false; }
    }
    *out_count = count;
    return true;
}

bool posting_request_read_period(args_reader *reader, posting_request_pair pairs[POSTING_APPROVE_PERIOD_MAX],
                                 posting_request_period *period, uint8_t *out_reason) {
    if (!args_known(reader, &PERIOD_KEYS) ||
        args_i64(reader, &FROM_FIELD, &period->from_utc) != ARGS_GIVEN ||
        args_i64(reader, &TO_FIELD, &period->to_utc) != ARGS_GIVEN ||
        period->to_utc < period->from_utc) {
        *out_reason = POSTING_REASON_BAD_PERIOD;
        return false;
    }
    return parse_period_items(reader, pairs, &period->count, out_reason);
}
