#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

static gbp_parse_scratch gbp_parse_duplicate_scratch;
static gbp_parsed gbp_parse_duplicate_parsed;
static char gbp_parse_duplicate_body[1400];

static void gbp_parse_duplicate_expect_bad_answer(ctest_t *test, uint16_t operation, uint16_t status,
                                                  const char *body) {
    gbp_parse_input input = gbp_pbench_input(operation, status, body);
    channels_done_arg done;
    gbp_parse_answer(&input, &gbp_parse_duplicate_scratch, &gbp_parse_duplicate_parsed);
    done = gbp_pbench_done_of(&gbp_parse_duplicate_parsed.result);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void gbp_parse_duplicate_build_error(char *body, size_t head_ascii, size_t tail_ascii) {
    static const char prefix[] = "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"";
    static const char suffix[] = "\"}}";
    static const char cyrillic[] = "\xd0\x97";
    size_t pos = sizeof prefix - 1;
    memcpy(body, prefix, pos);
    for (size_t idx = 0; idx < head_ascii; idx++) {
        body[pos] = 'a';
        pos += 1;
    }
    memcpy(body + pos, cyrillic, 2);
    pos += 2;
    for (size_t idx = 0; idx < tail_ascii; idx++) {
        body[pos] = 'b';
        pos += 1;
    }
    memcpy(body + pos, suffix, sizeof suffix);
}

static void t_duplicate_name_key_is_bad_answer(ctest_t *test) {
    static const char success_body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/first\","
        "\"name\":\"accounts/1/locations/2/localPosts/second\",\"state\":\"LIVE\"}";
    static const char row_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/first\","
        "\"name\":\"accounts/1/locations/2/localPosts/second\",\"state\":\"LIVE\"}]}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 200, success_body);
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_CHECK, 200, row_body);
}

static void t_duplicate_state_key_is_bad_answer(ctest_t *test) {
    static const char success_body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/first\","
        "\"state\":\"LIVE\",\"state\":\"PROCESSING\"}";
    static const char row_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/first\","
        "\"state\":\"LIVE\",\"state\":\"PROCESSING\"}]}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 200, success_body);
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_CHECK, 200, row_body);
}

static void t_duplicate_search_url_key_is_bad_answer(ctest_t *test) {
    static const char success_body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"searchUrl\":\"https://search.example/first\",\"searchUrl\":\"https://search.example/second\"}";
    static const char row_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"searchUrl\":\"https://search.example/first\",\"searchUrl\":\"https://search.example/second\"}]}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 200, success_body);
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_CHECK, 200, row_body);
}

static void t_duplicate_create_time_key_is_bad_answer(ctest_t *test) {
    static const char success_body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"createTime\":\"2026-01-31T20:00:00Z\",\"createTime\":\"2026-01-31T20:00:01Z\"}";
    static const char row_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"createTime\":\"2026-01-31T20:00:00Z\",\"createTime\":\"2026-01-31T20:00:01Z\"}]}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 200, success_body);
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_CHECK, 200, row_body);
}

static void t_duplicate_event_key_is_bad_answer(ctest_t *test) {
    static const char success_body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"event\":{\"title\":\"First\"},\"event\":{\"title\":\"Second\"}}";
    static const char row_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"event\":{\"title\":\"First\"},\"event\":{\"title\":\"Second\"}}]}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 200, success_body);
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_CHECK, 200, row_body);
}

static void t_duplicate_title_key_is_bad_answer(ctest_t *test) {
    static const char success_body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"event\":{\"title\":\"First\",\"title\":\"Second\"}}";
    static const char row_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/first\",\"state\":\"LIVE\","
        "\"event\":{\"title\":\"First\",\"title\":\"Second\"}}]}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 200, success_body);
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_CHECK, 200, row_body);
}

static void t_duplicate_error_key_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"One\"},"
        "\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"Two\"}}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 400, body);
}

static void t_duplicate_error_code_key_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"Nope\",\"code\":400}}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 400, body);
}

static void t_duplicate_error_status_key_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\","
        "\"status\":\"INVALID_ARGUMENT\",\"message\":\"Nope\"}}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 400, body);
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 401, body);
}

static void t_duplicate_error_message_key_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"One\",\"message\":\"Two\"}}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_SEND, 400, body);
}

static void t_duplicate_local_posts_key_is_bad_answer(ctest_t *test) {
    static const char body[] = "{\"localPosts\":[],\"localPosts\":[]}";
    gbp_parse_duplicate_expect_bad_answer(test, CHANNELS_OP_CHECK, 200, body);
}

static void t_duplicate_unread_keys_may_repeat(ctest_t *test) {
    static const char success_body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/u1\",\"state\":\"LIVE\","
        "\"updateTime\":\"first\",\"updateTime\":\"second\","
        "\"event\":{\"note\":\"first\",\"note\":\"second\",\"title\":\"Winter Show\"}}";
    static const char error_body[] =
        "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"Nope\","
        "\"details\":[1],\"details\":[2]},\"trace\":\"x\",\"trace\":\"y\"}";
    static const char check_body[] =
        "{\"nextPageToken\":\"first\",\"nextPageToken\":\"second\",\"localPosts\":[]}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, success_body);
    gbp_parse_answer(&input, &gbp_parse_duplicate_scratch, &gbp_parse_duplicate_parsed);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.result.outcome, OUTCALL_OUTCOME_OK);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, error_body);
    gbp_parse_answer(&input, &gbp_parse_duplicate_scratch, &gbp_parse_duplicate_parsed);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.message_bytes, 4);
    input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, check_body);
    gbp_parse_answer(&input, &gbp_parse_duplicate_scratch, &gbp_parse_duplicate_parsed);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.result.outcome, OUTCALL_OUTCOME_OK);
}

static void t_error_message_cuts_on_utf8_boundary(ctest_t *test) {
    gbp_parse_input input;
    gbp_parse_duplicate_build_error(gbp_parse_duplicate_body, 127, 0);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, gbp_parse_duplicate_body);
    gbp_parse_answer(&input, &gbp_parse_duplicate_scratch, &gbp_parse_duplicate_parsed);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.message_bytes, 127);
    CHECK_EQ_U64(test, (unsigned char)gbp_parse_duplicate_parsed.message[126], 'a');
    gbp_parse_duplicate_build_error(gbp_parse_duplicate_body, 126, 0);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, gbp_parse_duplicate_body);
    gbp_parse_answer(&input, &gbp_parse_duplicate_scratch, &gbp_parse_duplicate_parsed);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.message_bytes, 128);
    CHECK_EQ_U64(test, (unsigned char)gbp_parse_duplicate_parsed.message[126], 0xD0u);
    CHECK_EQ_U64(test, (unsigned char)gbp_parse_duplicate_parsed.message[127], 0x97u);
}

static void t_error_overlong_message_cuts_on_utf8_boundary(ctest_t *test) {
    gbp_parse_input input;
    gbp_parse_duplicate_build_error(gbp_parse_duplicate_body, 127, 1000);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, gbp_parse_duplicate_body);
    gbp_parse_answer(&input, &gbp_parse_duplicate_scratch, &gbp_parse_duplicate_parsed);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, gbp_parse_duplicate_parsed.message_bytes, 127);
    CHECK_EQ_U64(test, (unsigned char)gbp_parse_duplicate_parsed.message[126], 'a');
}

static void t_module_overlong_error_message_emits_refusal_text(ctest_t *test) {
    uint64_t go_seq;
    outcall_answered answered;
    ev_head head;
    const unsigned char *payload = NULL;
    channels_refusal_text refusal;
    gbp_parse_duplicate_build_error(gbp_parse_duplicate_body, 127, 1000);
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 400;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(gbp_parse_duplicate_body)),
                 EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 2);
    CHECK(test, gbp_pbench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_REFUSAL_TEXT);
    memcpy(&refusal, payload, sizeof refusal);
    CHECK_EQ_U64(test, refusal.text_bytes, 127);
    CHECK_EQ_U64(test, payload[sizeof refusal], 'a');
    CHECK_EQ_U64(test, payload[sizeof refusal + 126], 'a');
}

CTEST_SUITE("gbp_parse_duplicate",
            {"duplicate_name_key_is_bad_answer", t_duplicate_name_key_is_bad_answer},
            {"duplicate_state_key_is_bad_answer", t_duplicate_state_key_is_bad_answer},
            {"duplicate_search_url_key_is_bad_answer", t_duplicate_search_url_key_is_bad_answer},
            {"duplicate_create_time_key_is_bad_answer", t_duplicate_create_time_key_is_bad_answer},
            {"duplicate_event_key_is_bad_answer", t_duplicate_event_key_is_bad_answer},
            {"duplicate_title_key_is_bad_answer", t_duplicate_title_key_is_bad_answer},
            {"duplicate_error_key_is_bad_answer", t_duplicate_error_key_is_bad_answer},
            {"duplicate_error_code_key_is_bad_answer", t_duplicate_error_code_key_is_bad_answer},
            {"duplicate_error_status_key_is_bad_answer", t_duplicate_error_status_key_is_bad_answer},
            {"duplicate_error_message_key_is_bad_answer", t_duplicate_error_message_key_is_bad_answer},
            {"duplicate_local_posts_key_is_bad_answer", t_duplicate_local_posts_key_is_bad_answer},
            {"duplicate_unread_keys_may_repeat", t_duplicate_unread_keys_may_repeat},
            {"error_message_cuts_on_utf8_boundary", t_error_message_cuts_on_utf8_boundary},
            {"error_overlong_message_cuts_on_utf8_boundary", t_error_overlong_message_cuts_on_utf8_boundary},
            {"module_overlong_error_message_emits_refusal_text",
             t_module_overlong_error_message_emits_refusal_text})
