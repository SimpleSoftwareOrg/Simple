#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"
#include "drafting_history_helpers.h"

static drafting_state history_before;

static void t_older_facts_of_all_seven_kinds_do_nothing(ctest_t *test) {
    uint8_t event_id[16];
    drafting_evict_id(event_id, 1);
    CHECK(test, history_open(true));
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 86400, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S), EVTEST_OK);
    CHECK_EQ_I64(test, history_details(1, "Evening", 20), EVTEST_OK);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    history_before = *drafting_bench_state();
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 90000, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S - 1), EVTEST_OK);
    CHECK_EQ_I64(test, history_details(1, "Older", 10), EVTEST_OK);
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 86400, DRAFTING_STATUS_CANCELLED, HISTORY_NOW_S - 1), EVTEST_OK);
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 86400, DRAFTING_STATUS_HIDDEN, 0), EVTEST_OK);
    CHECK_EQ_I64(test, memcmp(&history_before, drafting_bench_state(), sizeof history_before), 0);
    CHECK_EQ_I64(test, drafting_bench_remove_event(event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
    history_before.times = drafting_bench_state()->times;
    CHECK_EQ_I64(test, memcmp(&history_before, drafting_bench_state(), sizeof history_before), 0);
}

static void t_whole_history_without_a_route_part_1(ctest_t *test) {
    history_part_start(test, false, 0u, HISTORY_FIRST_END);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1u);
    CHECK_EQ_U64(test, drafting_bench_total(), 1u);
    CHECK(test, history_matches_full(false, HISTORY_FIRST_END));
}

static void t_whole_history_without_a_route_part_2(ctest_t *test) {
    history_part_start(test, false, HISTORY_FIRST_END, HISTORY_SECOND_END);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 0u);
    CHECK_EQ_U64(test, drafting_bench_total(), 0u);
    CHECK(test, history_matches_full(false, HISTORY_SECOND_END));
}

static void t_whole_history_without_a_route_part_3(ctest_t *test) {
    history_part_start(test, false, HISTORY_SECOND_END, HISTORY_THIRD_END);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 0u);
    CHECK_EQ_U64(test, drafting_bench_total(), 0u);
    CHECK(test, history_matches_full(false, HISTORY_THIRD_END));
}

static void t_whole_history_without_a_route_part_4(ctest_t *test) {
    history_part_start(test, false, HISTORY_THIRD_END, HISTORY_EVENTS);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 0u);
    CHECK_EQ_U64(test, drafting_bench_total(), 0u);
    for (uint32_t number = 591; number < HISTORY_EVENTS; number++) {
        CHECK(test, drafting_evict_holds(drafting_bench_state(), number));
    }
    drafting_bench_set_time(HISTORY_NOW_S + 60);
    CHECK_EQ_I64(test, drafting_bench_tick(HISTORY_NOW_S + 60), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 0u);
    CHECK(test, history_matches_full(false, HISTORY_EVENTS));
}

static void t_ended_history_with_a_route_drafts_nothing(ctest_t *test) {
    CHECK(test, history_open(true));
    drafting_bench_set_time(HISTORY_NOW_S);
    CHECK_EQ_I64(test, drafting_bench_tick(HISTORY_NOW_S), EVTEST_OK);
    drafting_bench_forget();
    for (uint32_t number = 1; number <= 100; number++) {
        int64_t start_utc = HISTORY_NOW_S - 864000 + (int64_t)number;
        CHECK_EQ_I64(test, history_set(number, start_utc, DRAFTING_STATUS_PUBLISHED, start_utc - 86400), EVTEST_OK);
        CHECK_EQ_I64(test, history_details(number, "Evening", 20), EVTEST_OK);
    }
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    CHECK_EQ_U64(test, drafting_bench_total(), 1);
    CHECK_EQ_U64(test, history_ticks(3), 0);
}

static void history_check_wrong_times(ctest_t *test, uint32_t wrong_times, uint32_t drafts) {
    CHECK(test, history_open(true));
    for (uint32_t count = 0; count < wrong_times; count++) {
        int64_t wrong_s = 4000000000 + (int64_t)count;
        CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S - 86400, DRAFTING_STATUS_PUBLISHED, wrong_s), EVTEST_OK);
    }
    CHECK_EQ_U64(test, history_ticks(1), 0);
    for (uint32_t number = 2; number <= 200; number++) {
        int64_t start_utc = HISTORY_NOW_S - 864000 * 200 + (int64_t)number * 3600;
        CHECK_EQ_I64(test, history_set(number, start_utc, DRAFTING_STATUS_PUBLISHED, start_utc), EVTEST_OK);
    }
    CHECK_EQ_I64(test, history_set(300, HISTORY_NOW_S + 86400, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S + 1), EVTEST_OK);
    CHECK_EQ_I64(test, history_details(300, "Evening", 20), EVTEST_OK);
    CHECK(test, drafting_evict_holds(drafting_bench_state(), 300));
    CHECK_EQ_U64(test, history_ticks(3), drafts);
}

static void t_one_far_future_record_time_leaves_new_facts_new(ctest_t *test) {
    history_check_wrong_times(test, 1, 3);
}

static void t_two_far_future_record_times_do_not_stop_drafts(ctest_t *test) {
    history_check_wrong_times(test, 2, 3);
}

CTEST_SUITE("drafting_history",
            {"older_facts_of_all_seven_kinds_do_nothing", t_older_facts_of_all_seven_kinds_do_nothing},
            {"whole_history_without_a_route_part_1", t_whole_history_without_a_route_part_1},
            {"whole_history_without_a_route_part_2", t_whole_history_without_a_route_part_2},
            {"whole_history_without_a_route_part_3", t_whole_history_without_a_route_part_3},
            {"whole_history_without_a_route_part_4", t_whole_history_without_a_route_part_4},
            {"ended_history_with_a_route_drafts_nothing", t_ended_history_with_a_route_drafts_nothing},
            {"one_far_future_record_time_leaves_new_facts_new", t_one_far_future_record_time_leaves_new_facts_new},
            {"two_far_future_record_times_do_not_stop_drafts", t_two_far_future_record_times_do_not_stop_drafts})
