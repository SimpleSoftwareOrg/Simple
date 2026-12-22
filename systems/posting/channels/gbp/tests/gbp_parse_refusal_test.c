#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

static gbp_parse_scratch gbp_parse_refusal_scratch;
static gbp_parsed gbp_parse_refusal_parsed;
static char gbp_parse_refusal_long_body[1400];

static const char gbp_parse_refusal_search_prefix[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/post-abc_1\","
    "\"state\":\"LIVE\",\"searchUrl\":\"https://";
static const char gbp_parse_refusal_search_suffix[] = "\"}";
static const char gbp_parse_refusal_error_prefix[] =
    "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"";
static const char gbp_parse_refusal_error_suffix[] = "\"}}";
static const char gbp_parse_refusal_name_prefix[] = "{\"name\":\"accounts/1/locations/2/localPosts/";
static const char gbp_parse_refusal_name_suffix[] = "\",\"state\":\"LIVE\"}";

static void gbp_parse_refusal_fill_body(const char *prefix, size_t repeat, const char *suffix) {
    size_t prefix_len = strlen(prefix);
    size_t suffix_len = strlen(suffix);
    size_t idx = 0;
    memcpy(gbp_parse_refusal_long_body, prefix, prefix_len);
    for (idx = 0; idx < repeat; idx++) {
        gbp_parse_refusal_long_body[prefix_len + idx] = 'a';
    }
    memcpy(gbp_parse_refusal_long_body + prefix_len + repeat, suffix, suffix_len + 1u);
}

static void gbp_parse_refusal_expect_clean_parsed(ctest_t *test) {
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.remote_name_bytes, 0);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.search_url_bytes, 0);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.message_bytes, 0);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.post_state, 0);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.check_later, 0);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.gone_absent, 0);
}

static uint8_t gbp_parse_refusal_check_verdict(ctest_t *test, const char *body) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, body);
    channels_done_arg done;
    input.has_expect = 1;
    input.expect.title = core_str_from_cstr("Winter Show");
    input.expect.call_start_utc = GBP_PBENCH_START_UTC;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_OK);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    return done.check_verdict;
}

static void t_parse_answer_null_input_or_scratch_is_bad_answer(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, "{}");
    gbp_parse_answer(NULL, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 0);
    gbp_parse_refusal_expect_clean_parsed(test);
    gbp_parse_answer(&input, NULL, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.go_seq, 0);
    gbp_parse_refusal_expect_clean_parsed(test);
}

static void t_parse_answer_null_body_pointer_is_bad_answer(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, NULL);
    input.body = (core_str_t){NULL, 4};
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    gbp_parse_refusal_expect_clean_parsed(test);
}

static void t_parse_driver_tls_pre_send_is_unreachable(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    channels_done_arg done;
    input.answered.outcome = GBP_DRIVER_TLS;
    input.answered.exchanged = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 0);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.http_status, 0);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void t_parse_driver_too_large_and_no_room_are_too_large(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    channels_done_arg done;
    input.answered.outcome = GBP_DRIVER_TOO_LARGE;
    input.answered.exchanged = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_TOO_LARGE);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    input.answered.outcome = GBP_DRIVER_NO_ROOM;
    input.answered.exchanged = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_TOO_LARGE);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 0);
}

static void t_parse_driver_busy_is_limited_not_sent(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    channels_done_arg done;
    input.answered.outcome = GBP_DRIVER_BUSY;
    input.answered.exchanged = 1;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 0);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void t_parse_driver_bad_answer_and_again_outcomes(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    input.answered.outcome = GBP_DRIVER_BAD_ANSWER;
    input.answered.exchanged = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    input.answered.outcome = GBP_DRIVER_AGAIN;
    input.answered.exchanged = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 0);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    input.answered.outcome = GBP_DRIVER_AGAIN;
    input.answered.exchanged = 1;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 1);
}

static void t_parse_driver_pre_send_timeout_is_timeout_not_sent(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    channels_done_arg done;
    input.answered.outcome = GBP_DRIVER_TIMEOUT;
    input.answered.exchanged = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 0);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void t_token_refresh_401_403_429_and_404_outcomes(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_TOKEN_REFRESH, 401, "");
    channels_done_arg done;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.refresh_then_retry, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    input = gbp_pbench_input(CHANNELS_OP_TOKEN_REFRESH, 403, "");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.refresh_then_retry, 0);
    input = gbp_pbench_input(CHANNELS_OP_TOKEN_REFRESH, 429, "");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    input = gbp_pbench_input(CHANNELS_OP_TOKEN_REFRESH, 404, "");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_token_refresh_200_rejects_expiry_outside_bounds(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_TOKEN_REFRESH, 200, "");
    channels_done_arg done;
    input.answered.captured = 1;
    input.answered.plain_count = 1;
    input.answered.plain_state[GBP_PLAIN_EXPIRES_IN] = 1;
    input.answered.plain_number[GBP_PLAIN_EXPIRES_IN] = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, done.expires_in_s, 0);
    input.answered.plain_number[GBP_PLAIN_EXPIRES_IN] = 86401;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input.answered.plain_count = 0;
    input.answered.plain_number[GBP_PLAIN_EXPIRES_IN] = 1;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input.answered.plain_count = 1;
    input.answered.plain_state[GBP_PLAIN_EXPIRES_IN] = 0;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_token_refresh_200_accepts_expiry_1_and_86400(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_TOKEN_REFRESH, 200, "");
    channels_done_arg done;
    input.answered.captured = 1;
    input.answered.plain_count = 1;
    input.answered.plain_state[GBP_PLAIN_EXPIRES_IN] = 1;
    input.answered.plain_number[GBP_PLAIN_EXPIRES_IN] = 1;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_CAPTURED);
    CHECK_EQ_U64(test, done.expires_in_s, 1);
    input.answered.plain_number[GBP_PLAIN_EXPIRES_IN] = 86400;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.expires_in_s, 86400);
}

static void t_error_400_other_status_or_bad_fields_is_bad_answer(ctest_t *test) {
    static const char other_status[] =
        "{\"error\":{\"code\":400,\"status\":\"OTHER\",\"message\":\"Nope\"}}";
    static const char bad_code[] =
        "{\"error\":{\"code\":\"bad\",\"status\":\"INVALID_ARGUMENT\",\"message\":\"Nope\"}}";
    static const char duplicate_status[] =
        "{\"error\":{\"status\":\"INVALID_ARGUMENT\",\"status\":\"INVALID_ARGUMENT\"}}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 400, other_status);
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.message_bytes, 4);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, bad_code);
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    gbp_parse_refusal_expect_clean_parsed(test);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, duplicate_status);
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_error_429_404_500_set_their_error_kinds(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 429, "");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.error_kind, GBP_ERR_RESOURCE_EXHAUSTED);
    input = gbp_pbench_input(CHANNELS_OP_EDIT, 404, "");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.error_kind, GBP_ERR_NOT_FOUND);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.gone_absent, 1);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 500, "");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.error_kind, GBP_ERR_SERVER_ERROR);
}

static void t_http_unexpected_status_and_operation_are_bad_answer(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 204, "{}");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    gbp_parse_refusal_expect_clean_parsed(test);
    input = gbp_pbench_input(CHANNELS_OP_EDIT, 201, "{}");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_PUBLISH_STEP, 200, "{}");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 700, "{}");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.http_status, 0);
}

static void t_post_ok_bad_shape_or_missing_field_is_bad_answer(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, "{}");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    gbp_parse_refusal_expect_clean_parsed(test);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 200, "{\"state\":\"LIVE\"}");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 200,
                             "{\"name\":\"accounts/1/locations/2/localPosts/x\"}");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 200, "not-json");
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_post_ok_name_over_128_bytes_is_bad_answer(ctest_t *test) {
    gbp_parse_input input;
    gbp_parse_refusal_fill_body(gbp_parse_refusal_name_prefix, 95, gbp_parse_refusal_name_suffix);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 200, gbp_parse_refusal_long_body);
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    gbp_parse_refusal_expect_clean_parsed(test);
}

static void t_post_ok_duplicate_event_key_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/dup\",\"state\":\"LIVE\","
        "\"event\":{\"note\":\"first\"},\"event\":{\"title\":\"Winter Show\"}}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, body);
    channels_done_arg done;
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    done = gbp_pbench_done_of(&gbp_parse_refusal_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_check_malformed_list_responses_are_bad_answer(ctest_t *test) {
    static const char *const bodies[] = {
        "not-json",
        "[]",
        "{\"localPosts\":{}}",
        "{\"localPosts\":[1]}",
        "{\"localPosts\":[]} extra",
        "{\"localPosts\":[],\"localPosts\":[]}"
    };
    size_t idx = 0;
    for (idx = 0; idx < sizeof bodies / sizeof bodies[0]; idx++) {
        gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, bodies[idx]);
        gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
        CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.exchanged, 1);
    }
}

static void t_check_matched_post_without_valid_name_or_state_is_unsure(ctest_t *test) {
    static const char no_name[] =
        "{\"localPosts\":[{\"state\":\"LIVE\",\"event\":{\"title\":\"Winter Show\"},"
        "\"createTime\":\"2026-01-31T20:00:00Z\"}]}";
    static const char bad_name[] =
        "{\"localPosts\":[{\"name\":\"bad-name\",\"state\":\"LIVE\",\"event\":{\"title\":\"Winter Show\"},"
        "\"createTime\":\"2026-01-31T20:00:00Z\"}]}";
    static const char no_state[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/x\","
        "\"event\":{\"title\":\"Winter Show\"},\"createTime\":\"2026-01-31T20:00:00Z\"}]}";
    CHECK_EQ_U64(test, gbp_parse_refusal_check_verdict(test, no_name), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, gbp_parse_refusal_check_verdict(test, bad_name), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, gbp_parse_refusal_check_verdict(test, no_state), CHANNELS_CHECK_UNSURE);
}

static void t_check_present_post_with_overlong_short_id_is_unsure(ctest_t *test) {
    static const char body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/post_id_0123456789_0123456789_0123456789\","
        "\"state\":\"LIVE\",\"event\":{\"title\":\"Winter Show\"},\"createTime\":\"2026-01-31T20:00:00Z\"}]}";
    CHECK_EQ_U64(test, gbp_parse_refusal_check_verdict(test, body), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.remote_name_bytes, 74);
}

static void t_module_answered_missing_blob_is_bad_answer(ctest_t *test) {
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    answered.in_blob = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered_declared(&answered, core_str_from_cstr(""), 0), EVTEST_OK);
    CHECK(test, gbp_pbench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result.exchanged, 1);
}

static void t_module_answered_body_past_tail_is_bad_answer(ctest_t *test) {
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered_declared(&answered, core_str_from_cstr("{}"), 3), EVTEST_OK);
    CHECK(test, gbp_pbench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result.exchanged, 1);
}

static void t_module_drops_non_https_search_url_no_address(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/post-abc_1\","
        "\"state\":\"LIVE\",\"searchUrl\":\"http://search.example/post/1\"}";
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 1);
    CHECK(test, gbp_pbench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
}

static void t_module_search_url_513_bytes_returns_bad_answer(ctest_t *test) {
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    gbp_parse_refusal_fill_body(gbp_parse_refusal_search_prefix, 505, gbp_parse_refusal_search_suffix);
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(gbp_parse_refusal_long_body)),
                 EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 1);
    CHECK(test, gbp_pbench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_module_check_without_approved_content_is_unsure(ctest_t *test) {
    static const char body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/x\",\"state\":\"LIVE\","
        "\"event\":{\"title\":\"Winter Show\"},\"createTime\":\"2026-01-31T20:00:00Z\"}]}";
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    channels_done_arg done;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_CHECK, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK(test, gbp_pbench_result(&result));
    done = gbp_pbench_done_of(&result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void t_error_400_overlong_message_keeps_first_128_bytes(ctest_t *test) {
    gbp_parse_input input;
    gbp_parse_refusal_fill_body(gbp_parse_refusal_error_prefix, 1030, gbp_parse_refusal_error_suffix);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, gbp_parse_refusal_long_body);
    gbp_parse_answer(&input, &gbp_parse_refusal_scratch, &gbp_parse_refusal_parsed);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, gbp_parse_refusal_parsed.message_bytes, 128);
    CHECK_EQ_U64(test, (unsigned char)gbp_parse_refusal_parsed.message[0], 'a');
    CHECK_EQ_U64(test, (unsigned char)gbp_parse_refusal_parsed.message[127], 'a');
}

CTEST_SUITE("gbp_parse_refusal",
            {"parse_answer_null_input_or_scratch_is_bad_answer", t_parse_answer_null_input_or_scratch_is_bad_answer},
            {"parse_answer_null_body_pointer_is_bad_answer", t_parse_answer_null_body_pointer_is_bad_answer},
            {"parse_driver_tls_pre_send_is_unreachable", t_parse_driver_tls_pre_send_is_unreachable},
            {"parse_driver_too_large_and_no_room_are_too_large", t_parse_driver_too_large_and_no_room_are_too_large},
            {"parse_driver_busy_is_limited_not_sent", t_parse_driver_busy_is_limited_not_sent},
            {"parse_driver_bad_answer_and_again_outcomes", t_parse_driver_bad_answer_and_again_outcomes},
            {"parse_driver_pre_send_timeout_is_timeout_not_sent", t_parse_driver_pre_send_timeout_is_timeout_not_sent},
            {"token_refresh_401_403_429_and_404_outcomes", t_token_refresh_401_403_429_and_404_outcomes},
            {"token_refresh_200_rejects_expiry_outside_bounds", t_token_refresh_200_rejects_expiry_outside_bounds},
            {"token_refresh_200_accepts_expiry_1_and_86400", t_token_refresh_200_accepts_expiry_1_and_86400},
            {"error_400_other_status_or_bad_fields_is_bad_answer", t_error_400_other_status_or_bad_fields_is_bad_answer},
            {"error_429_404_500_set_their_error_kinds", t_error_429_404_500_set_their_error_kinds},
            {"http_unexpected_status_and_operation_are_bad_answer",
             t_http_unexpected_status_and_operation_are_bad_answer},
            {"post_ok_bad_shape_or_missing_field_is_bad_answer", t_post_ok_bad_shape_or_missing_field_is_bad_answer},
            {"post_ok_name_over_128_bytes_is_bad_answer", t_post_ok_name_over_128_bytes_is_bad_answer},
            {"post_ok_duplicate_event_key_is_bad_answer", t_post_ok_duplicate_event_key_is_bad_answer},
            {"check_malformed_list_responses_are_bad_answer", t_check_malformed_list_responses_are_bad_answer},
            {"check_matched_post_without_valid_name_or_state_is_unsure",
             t_check_matched_post_without_valid_name_or_state_is_unsure},
            {"check_present_post_with_overlong_short_id_is_unsure",
             t_check_present_post_with_overlong_short_id_is_unsure},
            {"module_answered_missing_blob_is_bad_answer", t_module_answered_missing_blob_is_bad_answer},
            {"module_answered_body_past_tail_is_bad_answer", t_module_answered_body_past_tail_is_bad_answer},
            {"module_drops_non_https_search_url_no_address", t_module_drops_non_https_search_url_no_address},
            {"module_search_url_513_bytes_returns_bad_answer", t_module_search_url_513_bytes_returns_bad_answer},
            {"module_check_without_approved_content_is_unsure", t_module_check_without_approved_content_is_unsure},
            {"error_400_overlong_message_keeps_first_128_bytes",
             t_error_400_overlong_message_keeps_first_128_bytes})
