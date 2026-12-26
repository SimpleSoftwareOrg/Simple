#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/stepguard/tests/guardbench.h"

static bool asked(uint32_t from_s) {
    evtest_wake_record wake = {0};
    if (evtest_wake_count(&guardbench_kit.bench) != 1 || !evtest_wake(&guardbench_kit.bench, 0, &wake)) return false;
    return wake.after_s == STEPGUARD_LOOK_S && wake.from_s == from_s;
}

static void t_a_look_is_asked_every_sixty_seconds(ctest_t *test) {
    CHECK(test, guardbench_begin());
    CHECK(test, asked(0));
    CHECK(test, guardbench_minutes(1) && asked(60));
    CHECK(test, guardbench_seconds(1) && asked(61));
    CHECK(test, guardbench_refuse_often(0, 3) && guardbench_minutes(1) && asked(121));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_counts()->wake_s, STEPGUARD_LOOK_S);
}

static void t_what_was_refused_before_a_start_is_reported_by_the_start(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 8));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
    CHECK(test, guardbench_start());
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.last_many.count, 8);
    CHECK(test, guardbench_start() && guardbench_minutes(5));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
}

static void t_a_report_lost_in_a_refused_step_is_made_by_the_next_one(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3) && guardbench_refuse_tick(0));
    CHECK_EQ_U64(test, guardbench_counts()->told, 0);
    CHECK(test, guardbench_seconds(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.last_many.count, 4);
}

static void t_the_longest_gap_of_the_clock_ends_every_wait(ctest_t *test) {
    const clock_tick longest = {.missed = UINT32_MAX, .at_s = UINT32_MAX};
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 2) && guardbench_minutes(1) && guardbench_refuse_often(0, 1));
    CHECK_EQ_I64(test, guardbench_fold(GUARDBENCH_TICK, &longest, sizeof longest), EVTEST_OK);
    CHECK_EQ_U64(test, guardbench_counts()->slots[0].count, 1);
    CHECK_EQ_U64(test, guardbench_counts()->slots[1].count, 0);
    CHECK_EQ_I64(test, guardbench_fold(GUARDBENCH_TICK, &longest, sizeof longest), EVTEST_OK);
    CHECK_EQ_U64(test, guardbench_counts()->slots[0].count, 0);
    CHECK_EQ_U64(test, guardbench_counts()->calm_s, 0);
}

static void t_a_replay_gives_the_same_state(ctest_t *test) {
    static stepguard_counts before;
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3) && guardbench_minutes(3) && guardbench_refuse_often(9, 2));
    CHECK(test, guardbench_start() && guardbench_minutes(2) && guardbench_refuse_often(1, 1));
    before = *guardbench_counts();
    CHECK_EQ_U64(test, before.episode, 6);
    CHECK_EQ_I64(test, evtest_kit_refold(&guardbench_kit), EVTEST_OK);
    CHECK(test, memcmp(&before, guardbench_counts(), sizeof before) == 0);
}

CTEST_SUITE("stepguard_look",
            {"a_look_is_asked_every_sixty_seconds", t_a_look_is_asked_every_sixty_seconds},
            {"what_was_refused_before_a_start_is_reported_by_the_start",
             t_what_was_refused_before_a_start_is_reported_by_the_start},
            {"a_report_lost_in_a_refused_step_is_made_by_the_next_one",
             t_a_report_lost_in_a_refused_step_is_made_by_the_next_one},
            {"the_longest_gap_of_the_clock_ends_every_wait", t_the_longest_gap_of_the_clock_ends_every_wait},
            {"a_replay_gives_the_same_state", t_a_replay_gives_the_same_state})
