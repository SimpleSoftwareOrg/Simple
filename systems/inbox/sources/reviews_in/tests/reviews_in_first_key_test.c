#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static const bench_answer_spec first_key_missing = {.driver_outcome = REVIEWS_IN_DRIVER_NO_SECRET};

static uint16_t first_key_wanted(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_want want;
    if (!reviews_in_bench_find_kind(SOURCES_OUTCALL_WANT, 0U, &head, &payload)) return 0U;
    memcpy(&want, payload, sizeof want);
    return want.operation;
}

static uint8_t first_key_ended(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    if (!reviews_in_bench_find_kind(SOURCES_POLL_ENDED, 0U, &head, &payload)) return 0U;
    memcpy(&ended, payload, sizeof ended);
    return ended.outcome;
}

static uint8_t first_key_reason(void) {
    uint8_t reason = 0U;
    return reviews_in_stopped(reviews_in_bench_poll(), &reason) ? reason : 0U;
}

static void first_key_asked(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer(&first_key_missing));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1U);
    CHECK_EQ_U64(test, first_key_wanted(), SOURCES_OP_REFRESH_TOKEN);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_POLL_ENDED), 0U);
}

static void t_the_first_poll_without_a_key_fetches_one(ctest_t *test) {
    first_key_asked(test);
    CHECK(test, reviews_in_bench_go_from_want(0U));
    CHECK(test, reviews_in_bench_answer_refresh(200U, 1U, 0U));
    CHECK_EQ_U64(test, first_key_wanted(), SOURCES_OP_LIST_REVIEWS);
    CHECK(test, reviews_in_bench_go_from_want(0U));
    CHECK(test, reviews_in_bench_answer_blob(200U, "{}", NULL));
    CHECK_EQ_U64(test, first_key_ended(), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, first_key_reason(), 0U);
}

static void t_one_poll_asks_for_one_key_only(ctest_t *test) {
    first_key_asked(test);
    CHECK(test, reviews_in_bench_go_from_want(0U));
    CHECK(test, reviews_in_bench_answer_refresh(200U, 1U, 0U));
    CHECK(test, reviews_in_bench_go_from_want(0U));
    CHECK(test, reviews_in_bench_answer(&first_key_missing));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 0U);
    CHECK_EQ_U64(test, first_key_ended(), OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, first_key_reason(), 0U);
}

static void t_keys_that_are_missing_end_the_poll_and_do_not_stop_the_source(ctest_t *test) {
    first_key_asked(test);
    CHECK(test, reviews_in_bench_go_from_want(0U));
    CHECK(test, reviews_in_bench_answer(&first_key_missing));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 0U);
    CHECK_EQ_U64(test, first_key_ended(), OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, first_key_reason(), 0U);
}

static void t_without_the_two_numbers_nothing_is_asked(ctest_t *test) {
    CHECK(test, reviews_in_bench_open_bare());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 0U);
    CHECK(test, !reviews_in_in_flight(reviews_in_bench_poll()));
}

static void t_a_number_with_other_signs_is_not_taken(ctest_t *test) {
    reviews_shared_target target;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_target("100001/x", "200002"));
    CHECK(test, reviews_in_bench_set_target("100001", "../2"));
    CHECK(test, reviews_in_target(reviews_in_bench_poll(), &target));
    CHECK(test, core_str_eq(target.account, core_str_from_cstr("100001")));
    CHECK(test, core_str_eq(target.location, core_str_from_cstr("200002")));
}

static void t_off_and_on_clears_the_stop(ctest_t *test) {
    first_key_asked(test);
    CHECK(test, reviews_in_bench_go_from_want(0U));
    CHECK(test, reviews_in_bench_answer_refresh(400U, 0U, 0U));
    CHECK_EQ_U64(test, first_key_reason(), SOURCES_STOP_UNAUTHORIZED);
    CHECK(test, reviews_in_bench_enable(0U));
    CHECK_EQ_U64(test, first_key_reason(), SOURCES_STOP_UNAUTHORIZED);
    CHECK(test, reviews_in_bench_enable(1U));
    CHECK_EQ_U64(test, first_key_reason(), 0U);
    CHECK(test, reviews_in_bench_refold());
    CHECK_EQ_U64(test, first_key_reason(), 0U);
}

CTEST_SUITE("reviews_in_first_key",
            {"the_first_poll_without_a_key_fetches_one", t_the_first_poll_without_a_key_fetches_one},
            {"one_poll_asks_for_one_key_only", t_one_poll_asks_for_one_key_only},
            {"keys_that_are_missing_end_the_poll_and_do_not_stop_the_source",
             t_keys_that_are_missing_end_the_poll_and_do_not_stop_the_source},
            {"without_the_two_numbers_nothing_is_asked", t_without_the_two_numbers_nothing_is_asked},
            {"a_number_with_other_signs_is_not_taken", t_a_number_with_other_signs_is_not_taken},
            {"off_and_on_clears_the_stop", t_off_and_on_clears_the_stop})
