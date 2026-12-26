#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/stepguard/tests/guardbench.h"

static void t_three_in_ten_minutes_are_reported_once(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 2) && guardbench_minutes(12));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
    CHECK(test, guardbench_refuse_often(0, 2) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
    CHECK(test, guardbench_refuse_often(0, 1) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.last_many.count, 3);
    CHECK(test, guardbench_refuse_often(0, 4) && guardbench_minutes(9));
    CHECK_EQ_U64(test, guardbench_told.many + guardbench_told.quiet, 1);
}

static void t_refused_steps_more_than_ten_minutes_apart_are_not_added_up(ctest_t *test) {
    CHECK(test, guardbench_begin());
    for (uint32_t index = 0; index < 6; index++) CHECK(test, guardbench_refuse_often(0, 1) && guardbench_minutes(5));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
    CHECK_EQ_U64(test, guardbench_counts()->episode, 6);
}

static bool three_with_five_minutes_between(uint32_t missed) {
    for (uint32_t index = 0; index < 2; index++) {
        if (!guardbench_refuse_often(0, 1) || !guardbench_minutes(5)) return false;
    }
    return guardbench_refuse_often(0, 1) && guardbench_tick(missed);
}

static void t_the_third_counts_until_the_first_is_ten_minutes_old(ctest_t *test) {
    CHECK(test, guardbench_begin() && three_with_five_minutes_between(STEPGUARD_LOOK_S - 2));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK(test, guardbench_begin() && three_with_five_minutes_between(STEPGUARD_LOOK_S - 1));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
}

static bool refuse_after(uint32_t seconds, uint32_t count) {
    return guardbench_seconds(seconds) && guardbench_refuse_often(0, count) && guardbench_seconds(1);
}

static void t_refused_steps_of_one_minute_share_a_slot(ctest_t *test) {
    CHECK(test, guardbench_begin() && refuse_after(0, 1) && refuse_after(58, 1));
    CHECK_EQ_U64(test, guardbench_counts()->slots[0].count, 2);
    CHECK_EQ_U64(test, guardbench_counts()->slots[0].left_s, 541);
    CHECK(test, refuse_after(0, 1));
    CHECK_EQ_U64(test, guardbench_counts()->slots[0].count, 1);
    CHECK_EQ_U64(test, guardbench_counts()->slots[0].left_s, 600);
    CHECK_EQ_U64(test, guardbench_counts()->slots[1].count, 2);
    CHECK_EQ_U64(test, guardbench_counts()->slots[1].left_s, 540);
}

static void t_several_between_two_ticks_join_the_open_slot(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 1) && guardbench_seconds(1));
    CHECK(test, guardbench_refuse_often(0, 2) && guardbench_seconds(1));
    CHECK_EQ_U64(test, guardbench_counts()->slots[0].count, 3);
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.last_many.count, 3);
}

static void t_a_refused_step_every_second_never_leaves_the_slots(ctest_t *test) {
    CHECK(test, guardbench_begin());
    for (uint32_t second = 0; second < 700; second++) CHECK(test, guardbench_refuse_often(0, 1) && guardbench_seconds(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    for (uint32_t slot = 1; slot < STEPGUARD_SLOTS; slot++) {
        CHECK_EQ_U64(test, guardbench_counts()->slots[slot].count, STEPGUARD_SLOT_S);
    }
}

static void t_the_report_says_since_when(ctest_t *test) {
    int64_t first_us;
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 1) && guardbench_minutes(6));
    first_us = guardbench_now_us;
    CHECK(test, guardbench_refuse_often(0, 1) && guardbench_minutes(6) && guardbench_refuse_often(0, 1) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
    CHECK(test, guardbench_refuse_often(0, 1) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_I64(test, guardbench_told.last_many.since_us, first_us);
}

static void t_the_first_of_several_between_two_ticks_gives_the_time(ctest_t *test) {
    int64_t first_us;
    CHECK(test, guardbench_begin());
    first_us = guardbench_now_us;
    for (uint32_t index = 0; index < 3; index++) {
        CHECK(test, guardbench_refuse_often(0, 1));
        guardbench_now_us += GUARDBENCH_SECOND_US;
    }
    CHECK(test, guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_I64(test, guardbench_told.last_many.since_us, first_us);
}

static void check_limit(ctest_t *test, uint32_t limit, uint32_t meant) {
    CHECK(test, guardbench_open(limit) && guardbench_start() && guardbench_refuse_often(0, meant - 1) && guardbench_seconds(1));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
    CHECK(test, guardbench_refuse_often(0, 1) && guardbench_seconds(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
}

static void t_the_limit_is_a_value_of_the_row_and_stays_below_eight(ctest_t *test) {
    for (uint32_t limit = 1; limit <= STEPGUARD_LIMIT_MAX; limit++) check_limit(test, limit, limit);
    check_limit(test, 0, STEPGUARD_LIMIT);
    check_limit(test, STEPGUARD_LIMIT_MAX + 1, STEPGUARD_LIMIT);
    check_limit(test, UINT32_MAX, STEPGUARD_LIMIT);
}

static void t_a_refusal_routed_back_from_another_system_is_not_counted(ctest_t *test) {
    const ev_step_refused refused = {.at_seq = 9, .origin_seq = 4, .reason = EV_REFUSED_BAD_LENGTH, .kind = 1, .origin_system = 2};
    static stepguard_counts before;
    CHECK(test, guardbench_begin());
    before = *guardbench_counts();
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_I64(test, guardbench_fold(EV_KIND_STEP_REFUSED, &refused, sizeof refused), EVTEST_OK);
    }
    CHECK(test, memcmp(&before, guardbench_counts(), sizeof before) == 0);
}

CTEST_SUITE("stepguard_window",
            {"three_in_ten_minutes_are_reported_once", t_three_in_ten_minutes_are_reported_once},
            {"refused_steps_more_than_ten_minutes_apart_are_not_added_up",
             t_refused_steps_more_than_ten_minutes_apart_are_not_added_up},
            {"the_third_counts_until_the_first_is_ten_minutes_old", t_the_third_counts_until_the_first_is_ten_minutes_old},
            {"refused_steps_of_one_minute_share_a_slot", t_refused_steps_of_one_minute_share_a_slot},
            {"several_between_two_ticks_join_the_open_slot", t_several_between_two_ticks_join_the_open_slot},
            {"a_refused_step_every_second_never_leaves_the_slots", t_a_refused_step_every_second_never_leaves_the_slots},
            {"the_report_says_since_when", t_the_report_says_since_when},
            {"the_first_of_several_between_two_ticks_gives_the_time",
             t_the_first_of_several_between_two_ticks_gives_the_time},
            {"the_limit_is_a_value_of_the_row_and_stays_below_eight",
             t_the_limit_is_a_value_of_the_row_and_stays_below_eight},
            {"a_refusal_routed_back_from_another_system_is_not_counted",
             t_a_refusal_routed_back_from_another_system_is_not_counted})
