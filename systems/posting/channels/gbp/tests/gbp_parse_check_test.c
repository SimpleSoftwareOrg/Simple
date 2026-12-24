#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

static gbp_parse_scratch scratch;
static gbp_parsed parsed;

static void t_check_finds_post_created_at_or_after_start_with_matching_title(ctest_t *test) {
    static const char body[] =
        "{\"localPosts\":["
        "{\"name\":\"accounts/1/locations/2/localPosts/old\",\"state\":\"LIVE\","
        "\"event\":{\"title\":\"Winter Show\"},\"createTime\":\"2026-01-31T19:59:59Z\"},"
        "{\"name\":\"accounts/1/locations/2/localPosts/new\",\"state\":\"LIVE\","
        "\"searchUrl\":\"https://search.example/new\",\"event\":{\"title\":\"Winter Show\"},"
        "\"createTime\":\"2026-01-31T20:00:00Z\"}"
        "]}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, body);
    channels_done_arg done;
    input.has_expect = 1;
    input.expect.title = core_str_from_cstr("Winter Show");
    input.expect.call_start_utc = GBP_PBENCH_START_UTC;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, parsed.post_state, GBP_POST_LIVE);
    CHECK(test, core_str_eq((core_str_t){done.remote_id, done.remote_id_bytes}, core_str_from_cstr("new")));
    CHECK(test, core_str_eq((core_str_t){parsed.search_url, parsed.search_url_bytes},
                            core_str_from_cstr("https://search.example/new")));
}

static void t_check_matches_escaped_cyrillic_title(ctest_t *test) {
    static const char body[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/cyr\","
        "\"state\":\"PROCESSING\",\"event\":{\"title\":\"\\u0417\\u0438\\u043c\\u0430\"},"
        "\"createTime\":\"2026-01-31T22:00:00+02:00\"}]}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, body);
    channels_done_arg done;
    input.has_expect = 1;
    input.expect.title = core_str_from_cstr("\xd0\x97\xd0\xb8\xd0\xbc\xd0\xb0");
    input.expect.call_start_utc = GBP_PBENCH_START_UTC;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, parsed.check_later, 1);
}

static void t_check_absent_on_empty_array_or_missing_key(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, "{}");
    channels_done_arg done;
    input.has_expect = 1;
    input.expect.title = core_str_from_cstr("Winter Show");
    input.expect.call_start_utc = GBP_PBENCH_START_UTC;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_ABSENT);
    input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, "{\"localPosts\":[]}");
    input.has_expect = 1;
    input.expect.title = core_str_from_cstr("Winter Show");
    input.expect.call_start_utc = GBP_PBENCH_START_UTC;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_ABSENT);
}

static void t_check_unsure_on_missing_time_or_no_expect_and_bad_on_malformed(ctest_t *test) {
    static const char no_time[] =
        "{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/x\",\"state\":\"LIVE\"}]}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, no_time);
    channels_done_arg done;
    input.has_expect = 1;
    input.expect.title = core_str_from_cstr("Winter Show");
    input.expect.call_start_utc = GBP_PBENCH_START_UTC;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
    input.has_expect = 0;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
    input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, "{\"localPosts\":null}");
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static const char check_two[] =
    "{\"localPosts\":["
    "{\"name\":\"accounts/1/locations/2/localPosts/theirs\",\"state\":\"LIVE\","
    "\"event\":{\"title\":\"Winter Show\"},\"createTime\":\"2026-01-31T20:03:00Z\"},"
    "{\"name\":\"accounts/1/locations/2/localPosts/ours\",\"state\":\"LIVE\","
    "\"event\":{\"title\":\"Winter Show\"},\"createTime\":\"2026-01-31T20:00:05Z\"}]}";
static const char check_one_of_more[] =
    "{\"localPosts\":["
    "{\"name\":\"accounts/1/locations/2/localPosts/theirs\",\"state\":\"LIVE\","
    "\"event\":{\"title\":\"Winter Show\"},\"createTime\":\"2026-01-31T20:03:00Z\"}],\"nextPageToken\":\"more\"}";

static channels_done_arg check_answer(const char *body, const char *own_id) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, body);
    input.has_expect = 1;
    input.expect.title = core_str_from_cstr("Winter Show");
    input.expect.call_start_utc = GBP_PBENCH_START_UTC;
    input.expect.own_id = core_str_from_cstr(own_id);
    gbp_parse_answer(&input, &scratch, &parsed);
    return gbp_pbench_done_of(&parsed.result);
}

static void t_check_unsure_when_two_posts_fit(ctest_t *test) {
    channels_done_arg done = check_answer(check_two, "");
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
    done = check_answer(check_two, "ours");
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK(test, core_str_eq((core_str_t){done.remote_id, done.remote_id_bytes}, core_str_from_cstr("ours")));
}

static void t_check_unsure_when_the_list_goes_on(ctest_t *test) {
    channels_done_arg done = check_answer(check_one_of_more, "");
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
    CHECK_EQ_U64(test, check_answer(check_one_of_more, "theirs").check_verdict, CHANNELS_CHECK_PRESENT);
}

CTEST_SUITE("gbp_parse_check",
            {"unsure_when_two_posts_fit", t_check_unsure_when_two_posts_fit},
            {"unsure_when_the_list_goes_on", t_check_unsure_when_the_list_goes_on},
            {"check_finds_post_created_at_or_after_start_with_matching_title",
             t_check_finds_post_created_at_or_after_start_with_matching_title},
            {"check_matches_escaped_cyrillic_title", t_check_matches_escaped_cyrillic_title},
            {"check_absent_on_empty_array_or_missing_key", t_check_absent_on_empty_array_or_missing_key},
            {"check_unsure_on_missing_time_or_no_expect_and_bad_on_malformed",
             t_check_unsure_on_missing_time_or_no_expect_and_bad_on_malformed})
