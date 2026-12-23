#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

static gbp_parse_scratch scratch;
static gbp_parsed parsed;

static uint8_t own_verdict(const char *body) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_CHECK, 200, body);
    input.has_expect = 1;
    input.expect.own_id = core_str_from_cstr("mine");
    gbp_parse_answer(&input, &scratch, &parsed);
    return gbp_pbench_done_of(&parsed.result).check_verdict;
}

static void t_a_list_with_the_post_says_present_in_any_state(ctest_t *test) {
    CHECK_EQ_U64(test, own_verdict("{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/mine\","
                                   "\"state\":\"LIVE\"}]}"), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, own_verdict("{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/mine\","
                                   "\"state\":\"BRAND_NEW\"}]}"), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, own_verdict("{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/mine\","
                                   "\"state\":\"REJECTED\"}]}"), CHANNELS_CHECK_REJECTED_AFTER);
}

static void t_a_whole_list_without_the_post_says_absent(ctest_t *test) {
    CHECK_EQ_U64(test, own_verdict("{}"), CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, own_verdict("{\"localPosts\":[{\"name\":\"accounts/1/locations/2/localPosts/other\","
                                   "\"state\":\"LIVE\"}]}"), CHANNELS_CHECK_ABSENT);
}

static void t_a_cut_off_list_is_not_certain(ctest_t *test) {
    CHECK_EQ_U64(test, own_verdict("{\"localPosts\":[],\"nextPageToken\":\"more\"}"), CHANNELS_CHECK_UNSURE);
}

CTEST_SUITE("gbp_parse_own",
            {"a_list_with_the_post_says_present_in_any_state", t_a_list_with_the_post_says_present_in_any_state},
            {"a_whole_list_without_the_post_says_absent", t_a_whole_list_without_the_post_says_absent},
            {"a_cut_off_list_is_not_certain", t_a_cut_off_list_is_not_certain})
