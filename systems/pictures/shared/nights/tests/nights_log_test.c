#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/shared/nights/tests/nights_bench.h"

enum { LOG_TODAY = 20000, LOG_WRONG = 40000 };

static const int64_t log_wrong_us = INT64_C(4000000000000000);

static void log_change_under_wrong_clocks(void) {
    nights_bench_open();
    nights_bench_time(log_wrong_us);
    nights_bench_event(1, LOG_TODAY + 5);
    nights_bench_name(1, "Old");
    nights_bench_day(LOG_TODAY);
    nights_bench_event(1, LOG_TODAY + 9);
    nights_bench_time(INT64_MIN);
    nights_bench_name(1, "New");
}

static void t_the_last_entry_wins_whatever_time_it_carries(ctest_t *test) {
    static nights_state kept;
    log_change_under_wrong_clocks();
    const nights_night *night = nights_bench_night(1);
    CHECK(test, night != NULL && night->end_s == (LOG_TODAY + 9) * (int64_t)NIGHTS_BENCH_DAY_S);
    CHECK(test, night != NULL && night->name_bytes == 3 && memcmp(night->name, "New", 3) == 0);
    memcpy(&kept, nights_bench_state(), sizeof kept);
    log_change_under_wrong_clocks();
    CHECK(test, memcmp(&kept, nights_bench_state(), sizeof kept) == 0);
}

static void t_a_removal_under_an_unsynced_clock_removes(ctest_t *test) {
    nights_bench_open();
    nights_bench_time(log_wrong_us);
    nights_bench_event(1, LOG_TODAY + 5);
    nights_bench_time(INT64_MIN);
    nights_bench_remove(1);
    CHECK(test, nights_bench_night(1) == NULL);
}

static void log_full(void) {
    nights_bench_open();
    nights_bench_day(LOG_TODAY);
    nights_bench_tick(LOG_TODAY);
    for (uint32_t night = 1; night <= 128; night++) nights_bench_event(night, LOG_TODAY + 100 + (int64_t)night);
}

static uint32_t log_lost(void) {
    uint32_t lost = 0;
    for (uint32_t night = 1; night <= 128; night++) lost += nights_bench_night(night) == NULL ? 1u : 0u;
    return lost;
}

static void t_one_wrong_future_entry_does_not_move_now(ctest_t *test) {
    log_full();
    nights_bench_time(log_wrong_us);
    nights_bench_event(129, LOG_TODAY + 500);
    CHECK_EQ_U64(test, log_lost(), 0);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 1);
}

static void t_one_wrong_future_tick_does_not_move_now(ctest_t *test) {
    log_full();
    nights_bench_tick(LOG_WRONG);
    for (uint32_t night = 129; night <= 148; night++) nights_bench_event(night, LOG_TODAY + 300 + (int64_t)night);
    nights_bench_tick(LOG_TODAY + 1);
    CHECK_EQ_U64(test, log_lost(), 0);
    CHECK_EQ_U64(test, nights_bench_book()->displaced, 0);
    CHECK_EQ_I64(test, nights_bench_book()->leap_us, 0);
}

static void t_an_upcoming_night_pushed_out_before_the_first_tick_is_counted(ctest_t *test) {
    nights_bench_open();
    nights_bench_day(LOG_TODAY);
    for (uint32_t night = 1; night <= 128; night++) nights_bench_event(night, LOG_TODAY + 100 + (int64_t)night);
    nights_bench_event(129, LOG_TODAY + 500);
    CHECK(test, nights_bench_night(1) == NULL);
    CHECK_EQ_U64(test, nights_bench_book()->displaced, 1);
}

static void t_a_night_running_past_midnight_is_over_only_at_its_end(ctest_t *test) {
    int64_t end_s = (LOG_TODAY + 1) * (int64_t)NIGHTS_BENCH_DAY_S + 14400;
    clock_tick tick = {.at_s = 0};
    log_full();
    nights_bench_remove(128);
    nights_bench_set(200, end_s - 21600, end_s);
    nights_bench_time((end_s - 1) * 1000000);
    (void)nights_bench_fold(SETS_CLOCK_TICK, &tick, sizeof tick);
    nights_bench_event(201, LOG_TODAY + 600);
    CHECK(test, nights_bench_night(200) != NULL && nights_bench_night(201) == NULL);
    nights_bench_time(end_s * 1000000);
    (void)nights_bench_fold(SETS_CLOCK_TICK, &tick, sizeof tick);
    nights_bench_event(201, LOG_TODAY + 600);
    CHECK(test, nights_bench_night(200) == NULL && nights_bench_night(201) != NULL);
}

static void log_past_night_with_everything(void) {
    uint8_t facts[NIGHTS_HASH_BYTES];
    log_full();
    nights_bench_name(1, "Name");
    nights_bench_lineup(1, "Ada", 3);
    nights_bench_series(1, 9);
    if (nights_bench_hash(1, facts)) nights_bench_ok(1, facts);
    nights_bench_tick(LOG_TODAY + 101);
    nights_bench_event(129, LOG_TODAY + 500);
}

static void t_a_past_night_moved_ahead_says_what_it_lost(ctest_t *test) {
    log_past_night_with_everything();
    CHECK(test, nights_bench_night(1) == NULL);
    nights_bench_tick(LOG_TODAY + 103);
    nights_bench_event(1, LOG_TODAY + 700);
    const nights_night *night = nights_bench_night(1);
    CHECK(test, night != NULL && nights_bench_book()->came_back == 1);
    CHECK_EQ_U64(test, nights_missing(night), NIGHTS_HAS_NAME | NIGHTS_HAS_CONTENT | NIGHTS_HAS_SERIES | NIGHTS_HAS_OKS);
    nights_bench_name(1, "Name");
    nights_bench_lineup(1, "Ada", 3);
    CHECK_EQ_U64(test, nights_missing(night), NIGHTS_HAS_SERIES | NIGHTS_HAS_OKS);
}

static void t_an_early_name_that_was_displaced_is_counted_as_missing(ctest_t *test) {
    log_full();
    nights_bench_name(500, "Early");
    CHECK_EQ_U64(test, nights_bench_book()->parts_dropped, 1);
    nights_bench_tick(LOG_TODAY + 102);
    nights_bench_event(500, LOG_TODAY + 600);
    CHECK_EQ_U64(test, nights_bench_book()->came_back, 1);
    CHECK_EQ_U64(test, nights_missing(nights_bench_night(500)), NIGHTS_HAS_NAME);
}

static void t_an_early_name_pushed_out_by_a_night_is_counted(ctest_t *test) {
    nights_bench_open();
    nights_bench_day(LOG_TODAY);
    for (uint32_t night = 1; night <= 127; night++) nights_bench_event(night, LOG_TODAY + 100 + (int64_t)night);
    nights_bench_name(500, "Early");
    nights_bench_event(128, LOG_TODAY + 499);
    CHECK_EQ_U64(test, nights_bench_book()->parts_dropped, 1);
    nights_bench_tick(LOG_TODAY + 102);
    nights_bench_event(500, LOG_TODAY + 600);
    CHECK_EQ_U64(test, nights_missing(nights_bench_night(500)), NIGHTS_HAS_NAME);
    CHECK_EQ_U64(test, nights_bench_book()->came_back, 1);
}

static void t_the_513th_lost_id_forgets_the_oldest_and_still_reads_unnamed(ctest_t *test) {
    log_full();
    for (uint32_t night = 1001; night <= 1513; night++) nights_bench_lineup(night, "Ada", 3);
    nights_bench_tick(LOG_TODAY + 103);
    nights_bench_event(1001, LOG_TODAY + 600);
    CHECK_EQ_U64(test, nights_missing(nights_bench_night(1001)), NIGHTS_HAS_NAME);
    nights_bench_event(1002, LOG_TODAY + 601);
    CHECK_EQ_U64(test, nights_missing(nights_bench_night(1002)), NIGHTS_HAS_NAME | NIGHTS_HAS_CONTENT);
    CHECK_EQ_U64(test, nights_bench_book()->came_back, 1);
}

CTEST_SUITE("nights_log",
            {"the_last_entry_wins_whatever_time_it_carries", t_the_last_entry_wins_whatever_time_it_carries},
            {"a_removal_under_an_unsynced_clock_removes", t_a_removal_under_an_unsynced_clock_removes},
            {"one_wrong_future_entry_does_not_move_now", t_one_wrong_future_entry_does_not_move_now},
            {"one_wrong_future_tick_does_not_move_now", t_one_wrong_future_tick_does_not_move_now},
            {"an_upcoming_night_pushed_out_before_the_first_tick_is_counted", t_an_upcoming_night_pushed_out_before_the_first_tick_is_counted},
            {"a_night_running_past_midnight_is_over_only_at_its_end", t_a_night_running_past_midnight_is_over_only_at_its_end},
            {"a_past_night_moved_ahead_says_what_it_lost", t_a_past_night_moved_ahead_says_what_it_lost},
            {"an_early_name_that_was_displaced_is_counted_as_missing", t_an_early_name_that_was_displaced_is_counted_as_missing},
            {"an_early_name_pushed_out_by_a_night_is_counted", t_an_early_name_pushed_out_by_a_night_is_counted},
            {"the_513th_lost_id_forgets_the_oldest_and_still_reads_unnamed", t_the_513th_lost_id_forgets_the_oldest_and_still_reads_unnamed})
