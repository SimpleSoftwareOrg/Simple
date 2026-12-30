#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_request/posting_request.h"

static const char *const SCHED_NAMES[] = {"post_id", "due_utc", "at"};

static const args_keys SCHED_KEYS = {.names = SCHED_NAMES, .count = 3, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field AT_FIELD = {.name = "at", .missing = NULL, .wrong = "bad"};
static const args_field DUE_FIELD = {.name = "due_utc", .missing = NULL, .wrong = "bad",
                                     .low = INT64_MIN, .high = INT64_MAX};

static uint8_t form_of(args_rc due, args_rc local, core_str_t text) {
    if (due == ARGS_GIVEN) return POSTING_WHEN_FORM_UTC;
    if (local == ARGS_ABSENT) return POSTING_WHEN_FORM_RHYTHM;
    return core_str_eq(text, core_str_from_cstr("now")) ? POSTING_WHEN_FORM_NOW : POSTING_WHEN_FORM_LOCAL;
}

posting_request_time_read posting_request_read_time(args_reader *reader, posting_request_time *wish) {
    core_str_t post_raw = {NULL, 0};
    args_rc due;
    args_rc local;
    *wish = (posting_request_time){.form = POSTING_WHEN_FORM_RHYTHM};
    args_known(reader, &SCHED_KEYS);
    if (args_string(reader, &POST_ID_FIELD, &post_raw) != ARGS_GIVEN ||
        !posting_fields_parse_hex(post_raw, wish->post_id, EDITORIAL_ID_BYTES)) {
        return POSTING_REQUEST_TIME_BAD;
    }
    due = args_i64(reader, &DUE_FIELD, &wish->due_utc);
    local = args_string(reader, &AT_FIELD, &wish->local);
    if (due == ARGS_FAILED || local == ARGS_FAILED) return POSTING_REQUEST_TIME_BAD;
    if (due == ARGS_GIVEN && local == ARGS_GIVEN) return POSTING_REQUEST_TIME_BOTH;
    wish->form = form_of(due, local, wish->local);
    return POSTING_REQUEST_TIME_OK;
}
