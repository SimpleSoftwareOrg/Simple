#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

static gbp_parse_scratch scratch;
static gbp_parsed parsed;

static void t_send_live_returns_ok_remote_id_and_search_url(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/post-abc_1\","
        "\"state\":\"LIVE\",\"searchUrl\":\"https://search.example/post/1\","
        "\"createTime\":\"2026-01-31T20:00:00Z\",\"updateTime\":\"2026-01-31T20:00:01Z\"}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, body);
    channels_done_arg done;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, parsed.post_state, GBP_POST_LIVE);
    CHECK_EQ_U64(test, parsed.check_later, 0);
    CHECK(test, core_str_eq((core_str_t){parsed.remote_name, parsed.remote_name_bytes},
                            core_str_from_cstr("accounts/100001/locations/200002/localPosts/post-abc_1")));
    CHECK(test, core_str_eq((core_str_t){done.remote_id, done.remote_id_bytes}, core_str_from_cstr("post-abc_1")));
    CHECK(test, core_str_eq((core_str_t){parsed.search_url, parsed.search_url_bytes},
                            core_str_from_cstr("https://search.example/post/1")));
}

static void t_send_processing_sets_check_later_and_keeps_remote_id(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/p9\",\"state\":\"PROCESSING\"}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 201, body);
    channels_done_arg done;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.post_state, GBP_POST_PROCESSING);
    CHECK_EQ_U64(test, parsed.check_later, 1);
    CHECK(test, core_str_eq((core_str_t){done.remote_id, done.remote_id_bytes},
                            core_str_from_cstr("accounts/1/locations/2/localPosts/p9")));
}

static void t_send_rejected_returns_refused_and_keeps_remote_id(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/rej-1\",\"state\":\"REJECTED\"}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, body);
    channels_done_arg done;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.post_state, GBP_POST_REJECTED);
    CHECK(test, core_str_eq((core_str_t){done.remote_id, done.remote_id_bytes}, core_str_from_cstr("rej-1")));
}

static void t_edit_live_succeeds_and_bad_shapes_fail_as_bad_answer(ctest_t *test) {
    static const char good[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/e1\",\"state\":\"LIVE\"}";
    static const char bad_state[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/e1\",\"state\":\"DRAFT\"}";
    static const char bad_name[] = "{\"name\":\"not-a-resource\",\"state\":\"LIVE\"}";
    static const char trailing[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/e1\",\"state\":\"LIVE\"} extra";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_EDIT, 200, good);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 200, bad_state);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 200, bad_name);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 200, trailing);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_overlong_short_id_refuses_ok_instead_of_truncating(ctest_t *test) {
    static const char body[] =
        "{\"name\":\"accounts/1/locations/2/localPosts/post_id_0123456789_0123456789_0123456789\","
        "\"state\":\"LIVE\"}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 200, body);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.post_state, GBP_POST_LIVE);
    CHECK_EQ_U64(test, parsed.remote_name_bytes, 74);
}

static void t_delete_accepts_empty_object_and_rejects_other_bodies(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_DELETE, 200, " { } ");
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    input = gbp_pbench_input(CHANNELS_OP_DELETE, 200, "{\"extra\":1}");
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input = gbp_pbench_input(CHANNELS_OP_DELETE, 200, "[]");
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

CTEST_SUITE("gbp_parse_post",
            {"send_live_returns_ok_remote_id_and_search_url", t_send_live_returns_ok_remote_id_and_search_url},
            {"send_processing_sets_check_later_and_keeps_remote_id",
             t_send_processing_sets_check_later_and_keeps_remote_id},
            {"send_rejected_returns_refused_and_keeps_remote_id", t_send_rejected_returns_refused_and_keeps_remote_id},
            {"edit_live_succeeds_and_bad_shapes_fail_as_bad_answer",
             t_edit_live_succeeds_and_bad_shapes_fail_as_bad_answer},
            {"overlong_short_id_refuses_ok_instead_of_truncating",
             t_overlong_short_id_refuses_ok_instead_of_truncating},
            {"delete_accepts_empty_object_and_rejects_other_bodies",
             t_delete_accepts_empty_object_and_rejects_other_bodies})
