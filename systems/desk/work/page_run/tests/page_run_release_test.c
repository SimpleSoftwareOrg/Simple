#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_bench.h"

static bool page_release_load(uint8_t own_test) {
    page_bench_plan plan = page_bench_usual();
    plan.own_test = own_test;
    return page_bench_open_unreleased() && page_bench_load(&plan) == EVTEST_OK;
}

static bool page_release_refused(void) {
    return page_bench_want(PAGE_BENCH_PLAN) == EVTEST_OK && page_bench_rejected(WORK_REJECT_NOT_RELEASED) && page_bench_state()->active == 0u;
}

static bool page_release_starts(void) {
    work_page_release_wanted wanted;
    return page_bench_want(PAGE_BENCH_PLAN) == EVTEST_OK && page_bench_said(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted) &&
           page_bench_state()->active == 1u && page_bench_through();
}

static void t_a_site_nobody_released_is_not_looked_at(ctest_t *test) {
    CHECK(test, page_release_load(1u));
    CHECK(test, page_release_refused());
    CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE, 1u, WORK_SENT_BY_HOST), EVTEST_OK);
    CHECK(test, page_release_starts());
}

static void t_a_release_from_the_host_counts_for_our_test_pages_only(ctest_t *test) {
    CHECK(test, page_release_load(0u));
    CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE, 1u, WORK_SENT_BY_HOST), EVTEST_OK);
    CHECK(test, page_release_refused());
}

static void t_a_release_from_the_club_opens_nothing_yet(ctest_t *test) {
    for (uint8_t own_test = 0u; own_test <= 1u; own_test++) {
        CHECK(test, page_release_load(own_test));
        CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE, 1u, WORK_SENT_BY_CLUB), EVTEST_OK);
        CHECK(test, page_release_refused());
    }
}

static void t_another_description_needs_another_release(ctest_t *test) {
    CHECK(test, page_release_load(1u));
    CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE + 1, 1u, WORK_SENT_BY_HOST), EVTEST_OK);
    CHECK(test, page_release_refused());
}

static void t_off_counts_from_either_sender(ctest_t *test) {
    for (uint8_t sender = WORK_SENT_BY_HOST; sender <= WORK_SENT_BY_MAX; sender++) {
        CHECK(test, page_release_load(1u));
        CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE, 1u, WORK_SENT_BY_HOST), EVTEST_OK);
        CHECK_EQ_I64(test, page_bench_looking(0u, 0u, sender), EVTEST_OK);
        CHECK(test, page_release_refused());
    }
}

static void t_a_release_taken_back_stops_the_run_in_every_state(ctest_t *test) {
    for (uint8_t page_state = WORK_PAGE_STATE_LOADING; page_state <= WORK_PAGE_STATE_LOOK; page_state++) {
        CHECK(test, page_bench_reach(page_state));
        CHECK_EQ_I64(test, page_bench_looking(0u, 0u, WORK_SENT_BY_CLUB), EVTEST_OK);
        CHECK(test, page_bench_stopped(WORK_PAGE_WHY_JOB, 0u));
        CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_PERSON));
    }
}

static void t_a_release_for_another_description_stops_the_run(ctest_t *test) {
    CHECK(test, page_bench_begin());
    CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE, 1u, WORK_SENT_BY_HOST), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE + 1, 1u, WORK_SENT_BY_CLUB), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1u);
    CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE + 1, 1u, WORK_SENT_BY_HOST), EVTEST_OK);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_JOB, 0u));
    CHECK_EQ_U64(test, page_bench_state()->active, 0u);
}

static void t_what_happens_to_another_site_stops_nothing(ctest_t *test) {
    work_site_looking_set other = {.changed_time_us = 1, .person_id = 4u, .sender = WORK_SENT_BY_HOST};
    site_rest_site_key(PAGE_BENCH_SITE_ID + 1, other.site_key);
    CHECK(test, page_bench_begin());
    CHECK_EQ_I64(test, page_bench_event(WORK_SITE_LOOKING_SET, &other, sizeof other), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0u);
    CHECK_EQ_U64(test, page_bench_state()->active, 1u);
}

static void t_a_release_stands_after_a_restart(ctest_t *test) {
    CHECK(test, page_release_load(1u));
    CHECK_EQ_I64(test, page_bench_looking(PAGE_BENCH_SITE, 1u, WORK_SENT_BY_HOST), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_restart(), EVTEST_OK);
    CHECK(test, page_release_starts());
    CHECK(test, page_release_load(1u));
    CHECK_EQ_I64(test, page_bench_restart(), EVTEST_OK);
    CHECK(test, page_release_refused());
}

CTEST_SUITE("page_run_release",
            {"a_site_nobody_released_is_not_looked_at", t_a_site_nobody_released_is_not_looked_at},
            {"a_release_from_the_host_counts_for_our_test_pages_only", t_a_release_from_the_host_counts_for_our_test_pages_only},
            {"a_release_from_the_club_opens_nothing_yet", t_a_release_from_the_club_opens_nothing_yet},
            {"another_description_needs_another_release", t_another_description_needs_another_release},
            {"off_counts_from_either_sender", t_off_counts_from_either_sender},
            {"a_release_taken_back_stops_the_run_in_every_state", t_a_release_taken_back_stops_the_run_in_every_state},
            {"a_release_for_another_description_stops_the_run", t_a_release_for_another_description_stops_the_run},
            {"what_happens_to_another_site_stops_nothing", t_what_happens_to_another_site_stops_nothing},
            {"a_release_stands_after_a_restart", t_a_release_stands_after_a_restart})
