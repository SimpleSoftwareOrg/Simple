#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/resilience/watch/outside/tests/outside_kit.h"

enum { CLOCK_DAY_S = 1766678400, CLOCK_YEAR_S = 31536000, CLOCK_ROUNDS = 500, CLOCK_RETIRED = 32 };

static outside_kit_run test_run;
static outside_rule test_rules[OUTSIDE_MAX_SETS];

static int64_t clock_us(int64_t sec) {
    return sec * OUTSIDE_MICROS_PER_S;
}

static bool clock_open(uint32_t copy_s, uint32_t restore_s, uint32_t oldest_s) {
    outside_rule rules[1] = {outside_kit_rule("factory", copy_s, restore_s, oldest_s)};
    return outside_kit_open(&test_run, rules, 1) && outside_kit_start(&test_run, 1, CLOCK_DAY_S) == EVTEST_OK;
}

static resilience_outside_seen clock_restored(int64_t taken_s, int64_t restored_s, uint8_t equal) {
    resilience_outside_seen seen = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, taken_s, 1000);
    seen.restored_us = clock_us(restored_s);
    seen.equal = equal;
    return seen;
}

static int64_t clock_until_warned(uint8_t what, int64_t since_s) {
    for (uint32_t round = 0; round < CLOCK_ROUNDS; round++) {
        int64_t at_s = outside_kit_tick_when_asked(&test_run);
        if (at_s == 0) return 0;
        if (outside_kit_has_warn(&test_run, "factory", what, since_s)) return at_s;
    }
    return 0;
}

static int64_t clock_until_over(uint8_t what) {
    for (uint32_t round = 0; round < CLOCK_ROUNDS; round++) {
        int64_t at_s = outside_kit_tick_when_asked(&test_run);
        if (at_s == 0) return 0;
        if (outside_kit_has_over(&test_run, "factory", what, RESILIENCE_OVER_WELL_AGAIN)) return at_s;
    }
    return 0;
}

static evtest_rc clock_send_at_unknown_time(const resilience_outside_seen *seen) {
    evtest_event event;
    memset(&event, 0, sizeof event);
    event.kind = RESILIENCE_WATCH_OUTSIDE_SEEN;
    event.len = sizeof *seen;
    event.payload = seen;
    event.time_us = INT64_MIN;
    return evtest_kit_step(&test_run.kit, &event);
}

static bool clock_good_at(int64_t sec) {
    return outside_is_good(outside_kit_book(&test_run), outside_kit_row(&test_run, "factory"), clock_us(sec));
}

static void t_a_time_in_the_future_counts_from_its_line(ctest_t *test) {
    int64_t told_s = (int64_t)CLOCK_DAY_S * 1000;
    int64_t line_s = CLOCK_DAY_S + 60;
    resilience_outside_seen seen = clock_restored(told_s, told_s, RESILIENCE_RESTORE_EQUAL);
    CHECK(test, clock_open(7200, 691200, 0));
    CHECK_EQ_I64(test, outside_kit_send(&test_run, line_s, &seen), EVTEST_OK);
    CHECK(test, clock_good_at(line_s));
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_OUTSIDE_LATE, line_s), line_s + 7200);
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_RESTORE_LATE, line_s), line_s + 691200);
    CHECK(test, !clock_good_at(CLOCK_DAY_S + CLOCK_YEAR_S));
    CHECK_EQ_I64(test, outside_kit_row(&test_run, "factory")->told_taken_us, clock_us(told_s));
    CHECK_EQ_I64(test, outside_kit_row(&test_run, "factory")->told_restored_us, clock_us(told_s));
}

static void t_the_same_line_told_again_makes_nothing_younger(ctest_t *test) {
    int64_t told_s = (int64_t)CLOCK_DAY_S * 1000;
    int64_t line_s = CLOCK_DAY_S + 60;
    resilience_outside_seen seen = clock_restored(told_s, told_s, RESILIENCE_RESTORE_EQUAL);
    CHECK(test, clock_open(7200, 691200, 0));
    CHECK_EQ_I64(test, outside_kit_send(&test_run, line_s, &seen), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, line_s + 3600, &seen), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_row(&test_run, "factory")->restored_us, clock_us(line_s));
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_OUTSIDE_LATE, line_s), line_s + 7200);
}

static void t_a_future_line_at_an_unknown_time_is_put_right(ctest_t *test) {
    int64_t told_s = (int64_t)CLOCK_DAY_S * 1000;
    int64_t line_s = CLOCK_DAY_S + 60;
    resilience_outside_seen seen = clock_restored(told_s, told_s, RESILIENCE_RESTORE_EQUAL);
    CHECK(test, clock_open(7200, 691200, 0));
    CHECK_EQ_I64(test, clock_send_at_unknown_time(&seen), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, line_s, &seen), EVTEST_OK);
    CHECK_EQ_I64(test, outside_kit_row(&test_run, "factory")->restored_us, clock_us(line_s));
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_OUTSIDE_LATE, line_s), line_s + 7200);
}

static void t_a_peak_from_the_future_ends_after_eight_days(ctest_t *test) {
    int64_t line_s = CLOCK_DAY_S + 60;
    int64_t at_s = line_s + 3600;
    resilience_outside_seen seen = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, (int64_t)CLOCK_DAY_S * 1000, 1000);
    CHECK(test, clock_open(7200, 691200, 0));
    CHECK_EQ_I64(test, outside_kit_send(&test_run, line_s, &seen), EVTEST_OK);
    seen.bytes = 800;
    seen.taken_us = clock_us(at_s);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, at_s, &seen), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, at_s));
    CHECK_EQ_I64(test, clock_until_over(RESILIENCE_WARNS_SET_SMALLER), line_s + 691200);
}

static void t_the_wakes_reach_both_limits(ctest_t *test) {
    int64_t taken_s = CLOCK_DAY_S + 50;
    resilience_outside_seen seen = clock_restored(taken_s, taken_s + 5, RESILIENCE_RESTORE_EQUAL);
    CHECK(test, clock_open(7200, 691200, 0));
    CHECK_EQ_I64(test, outside_kit_send(&test_run, taken_s + 10, &seen), EVTEST_OK);
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_OUTSIDE_LATE, taken_s), taken_s + 7200);
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_RESTORE_LATE, taken_s + 5), taken_s + 5 + 691200);
    CHECK_EQ_I64(test, outside_kit_tick_when_asked(&test_run), 0);
}

static void t_a_start_asks_for_a_silent_set(ctest_t *test) {
    CHECK(test, clock_open(7200, 691200, 0));
    CHECK_EQ_I64(test, test_run.asked_s, CLOCK_DAY_S + 3600);
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 2, CLOCK_DAY_S + 7000), EVTEST_OK);
    CHECK_EQ_I64(test, test_run.asked_s, CLOCK_DAY_S + 7200);
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_OUTSIDE_LATE, 0), CLOCK_DAY_S + 7200);
    CHECK_EQ_I64(test, clock_until_warned(RESILIENCE_WARNS_RESTORE_LATE, 0), CLOCK_DAY_S + 691200);
}

static void t_the_wakes_reach_the_end_of_a_smaller_set(ctest_t *test) {
    int64_t taken_s = CLOCK_DAY_S + 50;
    resilience_outside_seen seen = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, taken_s, 1000);
    CHECK(test, clock_open(60, 60, 0));
    CHECK_EQ_I64(test, outside_kit_send(&test_run, taken_s + 10, &seen), EVTEST_OK);
    seen.taken_us = clock_us(taken_s + 100);
    seen.bytes = 800;
    CHECK_EQ_I64(test, outside_kit_send(&test_run, taken_s + 110, &seen), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_SET_SMALLER, taken_s + 100));
    CHECK_EQ_I64(test, clock_until_over(RESILIENCE_WARNS_SET_SMALLER), taken_s + 691200);
}

static int64_t clock_short_history_ends(ctest_t *test, uint32_t oldest_limit_s) {
    int64_t line_s = CLOCK_DAY_S + 60;
    resilience_outside_seen seen = outside_kit_seen("factory", RESILIENCE_OUTSIDE_OK, line_s, 1000);
    seen.oldest_us = clock_us(CLOCK_DAY_S - 100);
    CHECK(test, clock_open(60, 60, oldest_limit_s));
    CHECK_EQ_I64(test, outside_kit_send(&test_run, line_s, &seen), EVTEST_OK);
    seen.oldest_us = clock_us(CLOCK_DAY_S);
    CHECK_EQ_I64(test, outside_kit_send(&test_run, line_s + 40, &seen), EVTEST_OK);
    CHECK(test, outside_kit_has_warn(&test_run, "factory", RESILIENCE_WARNS_HISTORY_SHORT, line_s + 40));
    return clock_until_over(RESILIENCE_WARNS_HISTORY_SHORT);
}

static void t_the_wakes_reach_the_end_of_a_short_history(ctest_t *test) {
    CHECK_EQ_I64(test, clock_short_history_ends(test, 259200), CLOCK_DAY_S + 259200);
    CHECK_EQ_I64(test, clock_short_history_ends(test, 2592000), CLOCK_DAY_S + 100 + 691200);
}

static void clock_fold_retired(ctest_t *test, const char *name, uint8_t what) {
    resilience_warned warned;
    evtest_event event;
    memset(&warned, 0, sizeof warned);
    memcpy(warned.set, name, strlen(name));
    warned.what = what;
    warned.since_us = 5;
    memset(&event, 0, sizeof event);
    event.kind = RESILIENCE_WATCH_WARNED;
    event.len = sizeof warned;
    event.payload = &warned;
    event.time_us = clock_us(100);
    CHECK_EQ_I64(test, evtest_kit_fold(&test_run.kit, &event), EVTEST_OK);
}

static void t_a_full_tick_asks_for_the_rest(ctest_t *test) {
    char name[16];
    for (uint32_t index = 0; index < OUTSIDE_MAX_SETS; index++) {
        (void)snprintf(name, sizeof name, "set-%u", index);
        test_rules[index] = outside_kit_rule(name, 0, 0, 0);
    }
    CHECK(test, outside_kit_open(&test_run, test_rules, OUTSIDE_MAX_SETS));
    CHECK_EQ_I64(test, outside_kit_start(&test_run, 1, 0), EVTEST_OK);
    for (uint32_t index = 0; index < CLOCK_RETIRED; index++) {
        (void)snprintf(name, sizeof name, "old-%u", index);
        clock_fold_retired(test, name, RESILIENCE_WARNS_OUTSIDE_LATE);
        clock_fold_retired(test, name, RESILIENCE_WARNS_OUTSIDE_FAILED);
        clock_fold_retired(test, name, RESILIENCE_WARNS_RESTORE_DIFFERS);
    }
    CHECK_EQ_I64(test, outside_kit_tick(&test_run, 700000), EVTEST_OK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), OUTSIDE_PER_TICK);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), OUTSIDE_PER_TICK);
    CHECK_EQ_I64(test, outside_kit_tick_when_asked(&test_run), 700001);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_WARNED), 0);
    CHECK_EQ_U64(test, outside_kit_count_kind(&test_run, RESILIENCE_WATCH_OVER), 32);
    CHECK_EQ_I64(test, outside_kit_tick_when_asked(&test_run), 0);
    CHECK_EQ_I64(test, evtest_kit_refold(&test_run.kit), EVTEST_OK);
}

CTEST_SUITE("outside_clock",
            {"a_time_in_the_future_counts_from_its_line", t_a_time_in_the_future_counts_from_its_line},
            {"the_same_line_told_again_makes_nothing_younger", t_the_same_line_told_again_makes_nothing_younger},
            {"a_future_line_at_an_unknown_time_is_put_right", t_a_future_line_at_an_unknown_time_is_put_right},
            {"a_peak_from_the_future_ends_after_eight_days", t_a_peak_from_the_future_ends_after_eight_days},
            {"the_wakes_reach_both_limits", t_the_wakes_reach_both_limits},
            {"a_start_asks_for_a_silent_set", t_a_start_asks_for_a_silent_set},
            {"the_wakes_reach_the_end_of_a_smaller_set", t_the_wakes_reach_the_end_of_a_smaller_set},
            {"the_wakes_reach_the_end_of_a_short_history", t_the_wakes_reach_the_end_of_a_short_history},
            {"a_full_tick_asks_for_the_rest", t_a_full_tick_asks_for_the_rest})
