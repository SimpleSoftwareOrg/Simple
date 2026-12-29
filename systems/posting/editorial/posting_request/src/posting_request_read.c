#include <string.h>

#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_request/posting_request.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char *const PAGE_NAMES[] = {"offset", "limit"};
static const char *const POST_NAMES[] = {"post_id"};
static const char *const EVENT_NAMES[] = {"event_id"};
static const char *const CLEAR_NAMES[] = {"site_id", "site", "reason", "stop_reason"};

static const args_keys NO_KEYS = {.names = NULL, .count = 0, .echo = ARGS_ECHO_NONE};
static const args_keys PAGE_KEYS = {.names = PAGE_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};
static const args_keys POST_KEYS = {.names = POST_NAMES, .count = 1, .echo = ARGS_ECHO_NONE};
static const args_keys EVENT_KEYS = {.names = EVENT_NAMES, .count = 1, .echo = ARGS_ECHO_NONE};
static const args_keys CLEAR_KEYS = {.names = CLEAR_NAMES, .count = 4, .echo = ARGS_ECHO_NONE};

static const args_field OFFSET_FIELD = {.name = "offset", .missing = NULL, .wrong = "bad",
                                        .low = 0, .high = POSTING_REQUEST_OFFSET_MAX};
static const args_field LIMIT_FIELD = {.name = "limit", .missing = NULL, .wrong = "bad",
                                       .low = 1, .high = POSTING_REQUEST_PAGE_MAX};
static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field EVENT_ID_FIELD = {.name = "event_id", .missing = "bad", .wrong = "bad"};
static const args_field SITE_ID_FIELD = {.name = "site_id", .wrong = "bad", .low = 1, .high = UINT16_MAX};
static const args_field SITE_FIELD = {.name = "site", .wrong = "bad", .low = 1, .high = UINT16_MAX};
static const args_field REASON_FIELD = {.name = "reason", .wrong = "bad", .low = 1, .high = POSTING_REQUEST_CLEAR_MAX};
static const args_field STOP_FIELD = {.name = "stop_reason", .wrong = "bad", .low = 1, .high = POSTING_REQUEST_CLEAR_MAX};

bool posting_request_read_nothing(args_reader *reader) {
    args_known(reader, &NO_KEYS);
    return !args_failing(reader);
}

bool posting_request_read_page(args_reader *reader, posting_request_page *page) {
    uint64_t offset = 0;
    uint64_t limit = POSTING_REQUEST_PAGE_MAX;
    args_known(reader, &PAGE_KEYS);
    if (args_failing(reader)) return false;
    if (args_u64(reader, &OFFSET_FIELD, &offset) == ARGS_FAILED) return false;
    if (args_u64(reader, &LIMIT_FIELD, &limit) == ARGS_FAILED) return false;
    return posting_values_narrow_u32((size_t)offset, &page->offset) && posting_values_narrow_u16((size_t)limit, &page->limit);
}

static bool read_only_id(args_reader *reader, const args_keys *keys, const args_field *field, uint8_t out[EDITORIAL_ID_BYTES]) {
    core_str_t raw = {NULL, 0};
    args_known(reader, keys);
    if (args_string(reader, field, &raw) != ARGS_GIVEN) return false;
    return posting_fields_parse_hex(raw, out, EDITORIAL_ID_BYTES);
}

bool posting_request_read_post(args_reader *reader, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return read_only_id(reader, &POST_KEYS, &POST_ID_FIELD, post_id);
}

bool posting_request_read_event(args_reader *reader, uint8_t event_id[EDITORIAL_ID_BYTES]) {
    return read_only_id(reader, &EVENT_KEYS, &EVENT_ID_FIELD, event_id);
}

static bool read_one_of(args_reader *reader, const args_field *primary, const args_field *alias, uint64_t *out) {
    uint64_t primary_value = 0;
    uint64_t alias_value = 0;
    args_rc primary_rc = args_u64(reader, primary, &primary_value);
    args_rc alias_rc = args_u64(reader, alias, &alias_value);
    if (args_failing(reader)) return false;
    if ((primary_rc == ARGS_GIVEN) == (alias_rc == ARGS_GIVEN)) {
        args_fail(reader, "bad");
        return false;
    }
    *out = primary_rc == ARGS_GIVEN ? primary_value : alias_value;
    return true;
}

bool posting_request_read_clear(args_reader *reader, posting_request_clear *clear) {
    uint64_t site = 0;
    uint64_t reason = 0;
    args_known(reader, &CLEAR_KEYS);
    if (args_failing(reader)) return false;
    if (!read_one_of(reader, &SITE_ID_FIELD, &SITE_FIELD, &site)) return false;
    if (!read_one_of(reader, &REASON_FIELD, &STOP_FIELD, &reason)) return false;
    return posting_values_narrow_u16((size_t)site, &clear->site_id) && posting_values_narrow_u8(reason, &clear->reason);
}
