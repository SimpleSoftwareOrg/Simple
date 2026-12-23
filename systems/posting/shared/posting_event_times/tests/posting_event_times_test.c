#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_event_times/tests/posting_event_times_kit.h"

static void t_the_table_has_these_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_EVENT_TIMES_ROWS, 512);
    CHECK_EQ_U64(test, POSTING_EVENT_TIMES_GONE, 1024);
    CHECK_EQ_U64(test, sizeof(posting_event_row), 88);
    CHECK_EQ_U64(test, sizeof(posting_event_gone), 24);
    CHECK_EQ_U64(test, sizeof(posting_event_times), 69680);
}

static void t_an_older_fact_changes_nothing(ctest_t *test) {
    times_kit_reset();
    CHECK(test, times_kit_set(1, 200, INT64_MAX));
    CHECK(test, !times_kit_news(1, POSTING_EVENT_CORE, 199));
    CHECK(test, !times_kit_set(1, 199, 0));
    CHECK_EQ_I64(test, times_kit_state.rows[0].end_utc, INT64_MAX);
    CHECK_EQ_I64(test, times_kit_state.rows[0].fact_seq[POSTING_EVENT_CORE], 200);
}

static void t_a_tie_goes_to_the_later_delivery(ctest_t *test) {
    times_kit_reset();
    CHECK(test, times_kit_set(1, 200, 5));
    CHECK(test, times_kit_news(1, POSTING_EVENT_CORE, 200));
    CHECK(test, times_kit_set(1, 200, 6));
    CHECK_EQ_I64(test, times_kit_state.rows[0].end_utc, 6);
}

static void t_imported_facts_go_by_their_numbers(ctest_t *test) {
    times_kit_reset();
    times_kit_at(INT64_MIN);
    CHECK(test, times_kit_put(1, POSTING_EVENT_NAME, 7));
    CHECK(test, times_kit_put(1, POSTING_EVENT_NAME, 8));
    CHECK(test, !times_kit_put(1, POSTING_EVENT_NAME, 6));
    CHECK(test, times_kit_put(1, POSTING_EVENT_SLUG, 6));
    CHECK(test, times_kit_put(2, POSTING_EVENT_NAME, 1));
    CHECK(test, !times_kit_put(2, POSTING_EVENT_NAME, 0));
    CHECK(test, times_kit_put(2, POSTING_EVENT_SLUG, 0));
}

static void t_each_kind_has_its_own_number(ctest_t *test) {
    times_kit_reset();
    CHECK(test, times_kit_put(1, POSTING_EVENT_NAME, 900));
    CHECK(test, times_kit_set(1, 100, INT64_MAX));
    for (uint32_t kind = POSTING_EVENT_SLUG; kind <= POSTING_EVENT_IMAGES; kind++) {
        CHECK(test, times_kit_put(1, (posting_event_fact_kind)kind, 100 + kind));
        CHECK(test, !times_kit_put(1, (posting_event_fact_kind)kind, 99 + kind));
    }
    CHECK_EQ_U64(test, times_kit_state.rows[0].held, 63);
}

static void t_a_removal_keeps_older_facts_out(ctest_t *test) {
    times_kit_reset();
    CHECK(test, times_kit_put(1, POSTING_EVENT_REMOVED, 500));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_ENDED);
    CHECK(test, !times_kit_set(1, 499, INT64_MAX));
    CHECK(test, !times_kit_put(1, POSTING_EVENT_NAME, 499));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_ENDED);
}

static void t_a_newer_set_brings_a_removed_event_back(ctest_t *test) {
    times_kit_reset();
    CHECK(test, times_kit_put(1, POSTING_EVENT_REMOVED, 500));
    CHECK(test, times_kit_set(1, 501, INT64_MAX));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UPCOMING);
    CHECK(test, !times_kit_put(1, POSTING_EVENT_NAME, 499));
}

static void t_an_older_removal_drops_only_what_is_older(ctest_t *test) {
    times_kit_reset();
    CHECK(test, times_kit_put(1, POSTING_EVENT_NAME, 400));
    CHECK(test, times_kit_set(1, 600, INT64_MAX));
    CHECK(test, !times_kit_news(1, POSTING_EVENT_REMOVED, 500));
    CHECK(test, times_kit_put(1, POSTING_EVENT_REMOVED, 500));
    CHECK(test, times_kit_holds(1, POSTING_EVENT_CORE));
    CHECK(test, !times_kit_holds(1, POSTING_EVENT_NAME));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UPCOMING);
}

static void t_a_removal_of_the_same_number_wins_when_it_comes_later(ctest_t *test) {
    times_kit_reset();
    CHECK(test, times_kit_set(1, 500, INT64_MAX));
    CHECK(test, times_kit_news(1, POSTING_EVENT_REMOVED, 500));
    CHECK(test, times_kit_put(1, POSTING_EVENT_REMOVED, 500));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_ENDED);
    CHECK(test, times_kit_set(1, 500, INT64_MAX));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UPCOMING);
}

static void t_the_newest_time_only_moves_forward(ctest_t *test) {
    times_kit_reset();
    CHECK_EQ_I64(test, posting_event_times_now(&times_kit_state), INT64_MIN);
    CHECK(test, !posting_event_times_is_late(&times_kit_state, INT64_MIN));
    posting_event_times_see(&times_kit_state, -1);
    CHECK_EQ_I64(test, posting_event_times_now(&times_kit_state), -1);
    posting_event_times_see(&times_kit_state, 2999999);
    posting_event_times_see(&times_kit_state, 0);
    CHECK_EQ_I64(test, posting_event_times_now(&times_kit_state), 2);
    CHECK(test, posting_event_times_is_late(&times_kit_state, 2999998));
    CHECK(test, !posting_event_times_is_late(&times_kit_state, 2999999));
}

static void t_one_far_future_time_does_not_move_now(ctest_t *test) {
    int64_t now_us = (int64_t)TIMES_KIT_NOW_S * 1000000;
    times_kit_reset();
    times_kit_at(now_us);
    CHECK(test, times_kit_set(1, 1, TIMES_KIT_NOW_S + 60));
    times_kit_at(INT64_MAX);
    CHECK(test, times_kit_set(2, 2, TIMES_KIT_NOW_S + 60));
    posting_event_times_see(&times_kit_state, INT64_MAX);
    CHECK_EQ_I64(test, posting_event_times_now(&times_kit_state), TIMES_KIT_NOW_S);
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UPCOMING);
    posting_event_times_see(&times_kit_state, now_us + 1000000);
    posting_event_times_see(&times_kit_state, INT64_MAX - 5);
    CHECK_EQ_I64(test, posting_event_times_now(&times_kit_state), TIMES_KIT_NOW_S + 1);
}

static void t_a_long_silence_ends_with_the_second_record(ctest_t *test) {
    int64_t now_us = (int64_t)TIMES_KIT_NOW_S * 1000000;
    int64_t year_us = INT64_C(366) * 86400 * 1000000;
    times_kit_reset();
    posting_event_times_see(&times_kit_state, now_us);
    posting_event_times_see(&times_kit_state, now_us + year_us);
    CHECK_EQ_I64(test, times_kit_state.newest_us, now_us + year_us);
    posting_event_times_see(&times_kit_state, now_us + 3 * year_us);
    CHECK_EQ_I64(test, times_kit_state.newest_us, now_us + year_us);
    posting_event_times_see(&times_kit_state, now_us + 3 * year_us + 1);
    CHECK_EQ_I64(test, times_kit_state.newest_us, now_us + 3 * year_us);
    CHECK_EQ_I64(test, times_kit_state.leap_us, 0);
}

static void t_a_tick_sets_now_also_backwards(ctest_t *test) {
    int64_t now_us = (int64_t)TIMES_KIT_NOW_S * 1000000;
    times_kit_reset();
    times_kit_at(now_us + INT64_C(300) * 86400 * 1000000);
    CHECK(test, times_kit_set(1, 1, TIMES_KIT_NOW_S + 60));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_ENDED);
    posting_event_times_tick(&times_kit_state, now_us);
    CHECK_EQ_I64(test, posting_event_times_now(&times_kit_state), TIMES_KIT_NOW_S);
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UPCOMING);
    CHECK(test, !posting_event_times_is_late(&times_kit_state, now_us));
    CHECK(test, posting_event_times_is_late(&times_kit_state, now_us - 1));
}

static void t_a_tick_more_than_366_days_ahead_is_believed_at_the_second(ctest_t *test) {
    int64_t now_us = (int64_t)TIMES_KIT_NOW_S * 1000000;
    int64_t far_us = now_us + INT64_C(50) * 366 * 86400 * 1000000;
    times_kit_reset();
    posting_event_times_tick(&times_kit_state, now_us);
    posting_event_times_tick(&times_kit_state, far_us);
    CHECK_EQ_I64(test, times_kit_state.newest_us, now_us);
    posting_event_times_tick(&times_kit_state, now_us + 1);
    CHECK_EQ_I64(test, times_kit_state.leap_us, 0);
    posting_event_times_tick(&times_kit_state, far_us);
    posting_event_times_tick(&times_kit_state, far_us + 1);
    CHECK_EQ_I64(test, times_kit_state.newest_us, far_us);
    posting_event_times_tick(&times_kit_state, now_us + 2);
    CHECK_EQ_I64(test, times_kit_state.newest_us, now_us + 2);
}

static void t_a_tick_without_a_time_changes_nothing(ctest_t *test) {
    times_kit_reset();
    posting_event_times_tick(&times_kit_state, INT64_MIN);
    posting_event_times_tick(&times_kit_state, 0);
    CHECK_EQ_U64(test, times_kit_state.has_newest, 0);
    posting_event_times_tick(&times_kit_state, 5000000);
    posting_event_times_tick(&times_kit_state, INT64_MIN);
    CHECK_EQ_I64(test, posting_event_times_now(&times_kit_state), 5);
}

static void t_an_event_has_ended_one_second_after_its_end(ctest_t *test) {
    times_kit_reset();
    times_kit_at(10000000);
    CHECK(test, times_kit_set(1, 1, 10));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UPCOMING);
    posting_event_times_see(&times_kit_state, 11000000);
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_ENDED);
}

static void t_an_event_without_a_set_is_unknown(ctest_t *test) {
    times_kit_reset();
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UNKNOWN);
    CHECK(test, times_kit_put(1, POSTING_EVENT_NAME, 5));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UNKNOWN);
}

static void t_a_kind_out_of_range_is_refused(ctest_t *test) {
    times_kit_reset();
    CHECK(test, !times_kit_news(1, (posting_event_fact_kind)7, 5));
    CHECK(test, !times_kit_put(1, (posting_event_fact_kind)7, 5));
    CHECK_EQ_U64(test, times_kit_state.rows[0].used, 0);
    CHECK_EQ_U64(test, times_kit_state.has_newest, 0);
    CHECK_EQ_U64(test, times_kit_state.highest_seq, 0);
}

CTEST_SUITE("posting_event_times", {"the_table_has_these_sizes", t_the_table_has_these_sizes},
            {"an_older_fact_changes_nothing", t_an_older_fact_changes_nothing},
            {"a_tie_goes_to_the_later_delivery", t_a_tie_goes_to_the_later_delivery},
            {"imported_facts_go_by_their_numbers", t_imported_facts_go_by_their_numbers},
            {"each_kind_has_its_own_number", t_each_kind_has_its_own_number},
            {"a_removal_keeps_older_facts_out", t_a_removal_keeps_older_facts_out},
            {"a_newer_set_brings_a_removed_event_back", t_a_newer_set_brings_a_removed_event_back},
            {"an_older_removal_drops_only_what_is_older", t_an_older_removal_drops_only_what_is_older},
            {"a_removal_of_the_same_number_wins_when_it_comes_later", t_a_removal_of_the_same_number_wins_when_it_comes_later},
            {"the_newest_time_only_moves_forward", t_the_newest_time_only_moves_forward},
            {"one_far_future_time_does_not_move_now", t_one_far_future_time_does_not_move_now},
            {"a_long_silence_ends_with_the_second_record", t_a_long_silence_ends_with_the_second_record},
            {"a_tick_sets_now_also_backwards", t_a_tick_sets_now_also_backwards},
            {"a_tick_more_than_366_days_ahead_is_believed_at_the_second", t_a_tick_more_than_366_days_ahead_is_believed_at_the_second},
            {"a_tick_without_a_time_changes_nothing", t_a_tick_without_a_time_changes_nothing},
            {"an_event_has_ended_one_second_after_its_end", t_an_event_has_ended_one_second_after_its_end},
            {"an_event_without_a_set_is_unknown", t_an_event_without_a_set_is_unknown},
            {"a_kind_out_of_range_is_refused", t_a_kind_out_of_range_is_refused})
