#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

static void t_module_claims_service_3_go_and_ignores_unknown_seq(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/m1\",\"state\":\"LIVE\"}";
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    channels_done_arg done;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    CHECK(test, go_seq != 0);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq + 99;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 0);
    answered.go_seq = go_seq;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK(test, gbp_pbench_result(&result));
    done = gbp_pbench_done_of(&result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, core_str_eq((core_str_t){done.remote_id, done.remote_id_bytes},
                            core_str_from_cstr("accounts/1/locations/2/localPosts/m1")));
}

static void t_module_ignores_other_service_and_clears_on_start(ctest_t *test) {
    uint64_t go_seq;
    outcall_answered answered;
    CHECK(test, gbp_pbench_open());
    CHECK(test, gbp_pbench_fold_go(4, CHANNELS_OP_SEND, 1) != 0);
    CHECK_EQ_U64(test, gbp_pbench_state()->calls[0].go_seq, 0);
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_DELETE, 2);
    CHECK(test, go_seq != 0);
    CHECK(test, gbp_pbench_start(2));
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr("{}")), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 0);
}

static void t_module_reports_no_secret_and_handles_missing_driver_secret(ctest_t *test) {
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    channels_done_arg done;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, 3);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.outcome = GBP_DRIVER_NO_SECRET;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr("")), EVTEST_OK);
    CHECK(test, gbp_pbench_result(&result));
    done = gbp_pbench_done_of(&result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void t_module_emits_refusal_text_before_result(ctest_t *test) {
    static const char body[] =
        "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"Bad\\u0007 summary\"}}";
    uint64_t go_seq;
    outcall_answered answered;
    ev_head head;
    const unsigned char *payload = NULL;
    channels_refusal_text refusal;
    outcall_result result;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 400;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 2);
    CHECK(test, gbp_pbench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_REFUSAL_TEXT);
    memcpy(&refusal, payload, sizeof refusal);
    CHECK_EQ_U64(test, refusal.pub_id[0], 0x47u);
    CHECK_EQ_U64(test, refusal.channel, GBP_CHANNEL_SLOT);
    CHECK_EQ_U64(test, refusal.http_status, 400);
    CHECK(test, core_str_eq((core_str_t){(const char *)(payload + sizeof refusal), refusal.text_bytes},
                            core_str_from_cstr("Bad  summary")));
    CHECK(test, gbp_pbench_output(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
}

static uint8_t run_gbp_check(ctest_t *test, const char *body) {
    uint64_t go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_CHECK, GBP_PBENCH_CALL);
    outcall_answered answered;
    outcall_result result;
    channels_done_arg done;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK(test, gbp_pbench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    done = gbp_pbench_done_of(&result);
    return done.check_verdict;
}

static void t_module_check_verdicts_use_approved_content_title(ctest_t *test) {
    static const char match_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/m9\",\"state\":\"LIVE\","
        "\"createTime\":\"1970-01-01T00:00:05Z\",\"event\":{\"title\":\"Winter Show\","
        "\"schedule\":{\"startDate\":{\"year\":2026,\"month\":2,\"day\":1},\"startTime\":{\"hours\":22}}}}]}";
    static const char wrong_body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/m9\",\"state\":\"LIVE\","
        "\"createTime\":\"1970-01-01T00:00:05Z\",\"event\":{\"title\":\"Other Event\"}}]}";
    CHECK(test, gbp_pbench_open());
    gbp_pbench_seed_content("Winter Show", 1u);
    CHECK_EQ_U64(test, run_gbp_check(test, match_body), 1);
    CHECK_EQ_U64(test, run_gbp_check(test, wrong_body), 2);
    gbp_pbench_seed_content("Winter Show", 0u);
    CHECK_EQ_U64(test, run_gbp_check(test, match_body), 3);
}

static void t_gbp_module_send_answer_with_search_url_emits_address(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/post-abc_1\","
        "\"state\":\"LIVE\",\"searchUrl\":\"https://search.example/post/1\"}";
    uint64_t go_seq;
    outcall_answered answered;
    ev_head head;
    const unsigned char *payload = NULL;
    channels_address address;
    outcall_result result;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered); answered.go_seq = go_seq; answered.status = 200; answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(body)), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 2);
    CHECK(test, gbp_pbench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_ADDRESS); CHECK_EQ_U64(test, head.len, 24 + 29);
    memcpy(&address, payload, sizeof address);
    CHECK_EQ_U64(test, address.pub_id[0], 0x47u); CHECK_EQ_U64(test, address.channel, GBP_CHANNEL_SLOT);
    CHECK_EQ_U64(test, address.url_bytes, 29);
    CHECK(test, core_str_eq((core_str_t){(const char *)(payload + sizeof address), address.url_bytes},
                            core_str_from_cstr("https://search.example/post/1")));
    CHECK(test, gbp_pbench_output(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT); memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
}

static void t_gbp_module_drops_search_url_with_credentials_or_token(ctest_t *test) {
    static const char credential[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/post-abc_1\","
        "\"state\":\"LIVE\",\"searchUrl\":\"https://user:pass@search.example/post/1\"}";
    static const char token_query[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/post-abc_1\","
        "\"state\":\"LIVE\",\"searchUrl\":\"https://search.example/post/1?access_token=abc\"}";
    uint64_t go_seq;
    outcall_answered answered;
    outcall_result result;
    CHECK(test, gbp_pbench_open());
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(credential)), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 1);
    CHECK(test, gbp_pbench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    go_seq = gbp_pbench_fold_go(GBP_SERVICE, CHANNELS_OP_SEND, GBP_PBENCH_CALL + 1);
    answered.go_seq = go_seq;
    CHECK_EQ_I64(test, gbp_pbench_step_answered(&answered, core_str_from_cstr(token_query)), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_pbench_outputs(), 1);
    CHECK(test, gbp_pbench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
}

CTEST_SUITE("gbp_parse_module",
            {"module_claims_service_3_go_and_ignores_unknown_seq",
             t_module_claims_service_3_go_and_ignores_unknown_seq},
            {"module_ignores_other_service_and_clears_on_start", t_module_ignores_other_service_and_clears_on_start},
            {"module_reports_no_secret_and_handles_missing_driver_secret",
             t_module_reports_no_secret_and_handles_missing_driver_secret},
            {"module_emits_refusal_text_before_result", t_module_emits_refusal_text_before_result},
            {"module_check_verdicts_use_approved_content_title",
             t_module_check_verdicts_use_approved_content_title},
            {"module_send_answer_with_search_url_emits_address_before_result",
             t_gbp_module_send_answer_with_search_url_emits_address},
            {"module_drops_search_url_with_credentials_or_token_query",
             t_gbp_module_drops_search_url_with_credentials_or_token})
