#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/tests/relguard_kit.h"

enum { MILLI = 1000000, LATE = 50 * MILLI, MISSES = 20, ENOUGH = 200, WINDOW = 1000, STEP = 10000 };

static const uint64_t HOLD_NS = KIT_START_NS + 2000000000;
static const uint64_t STOP_NS = KIT_START_NS + 10000000000;

static relguard_answer compared(relguard *guard, relguard_verdict verdict, uint32_t times) {
    relguard_answer answer = relguard_look(guard, KIT_START_NS);
    for (uint32_t index = 0; index < times; index++) answer = relguard_compared(guard, verdict, KIT_START_NS);
    return answer;
}

static relguard_answer waited(relguard *guard, relguard_side side, uint64_t wait_ns) {
    return relguard_waited(guard, side, wait_ns, KIT_START_NS);
}

static void t_the_first_different_answer_stops(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, compared(guard, RELGUARD_SAME, WINDOW));
    relguard_kit_quiet(test, compared(guard, RELGUARD_CHANGED, WINDOW));
    relguard_kit_stopped(test, compared(guard, RELGUARD_OUTSIDE, 1), RELGUARD_DIFFERENT, (relguard_kit_edge){1, 1});
}

static void t_an_unknown_verdict_counts_as_different(ctest_t *test) {
    relguard_kit_stopped(test, compared(relguard_kit_guard(), (relguard_verdict)(RELGUARD_OUTSIDE + 1), 1), RELGUARD_DIFFERENT,
                         (relguard_kit_edge){1, 1});
}

static void t_a_change_that_never_shows_stops_at_20(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, compared(guard, RELGUARD_UNCHANGED, MISSES - 1));
    relguard_kit_quiet(test, compared(guard, RELGUARD_SAME, WINDOW));
    relguard_kit_stopped(test, compared(guard, RELGUARD_UNCHANGED, 1), RELGUARD_MISSING, (relguard_kit_edge){MISSES, MISSES});
}

static void t_a_change_that_showed_once_is_not_missing(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, compared(guard, RELGUARD_UNCHANGED, MISSES - 1));
    relguard_kit_quiet(test, compared(guard, RELGUARD_CHANGED, 1));
    relguard_kit_quiet(test, compared(guard, RELGUARD_UNCHANGED, WINDOW));
}

static void t_a_dead_process_stops_the_first_time(ctest_t *test) {
    relguard_kit_stopped(test, relguard_died(relguard_kit_guard()), RELGUARD_DIED, (relguard_kit_edge){1, 1});
}

static void t_a_request_stops_at_once(ctest_t *test) {
    relguard_kit_stopped(test, relguard_asked(relguard_kit_guard()), RELGUARD_ASKED, (relguard_kit_edge){1, 1});
}

static void t_an_answer_may_wait_50_ms(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    CHECK_EQ_U64(test, relguard_patience_ns(guard), LATE);
    relguard_kit_quiet(test, waited(guard, RELGUARD_NEW, LATE));
    relguard_kit_stopped(test, waited(guard, RELGUARD_NEW, LATE + 1), RELGUARD_LATE, (relguard_kit_edge){LATE + 1, LATE});
}

static void t_an_answer_may_wait_4_times_what_the_old_one_needs(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, LATE / 4));
    CHECK_EQ_U64(test, relguard_patience_ns(guard), LATE);
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, LATE));
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, 1));
    CHECK_EQ_U64(test, relguard_patience_ns(guard), 4 * LATE);
    relguard_kit_quiet(test, waited(guard, RELGUARD_NEW, 4 * LATE));
    relguard_kit_stopped(test, waited(guard, RELGUARD_NEW, 4 * LATE + 1), RELGUARD_LATE,
                         (relguard_kit_edge){4 * LATE + 1, 4 * LATE});
}

static void t_a_slow_wait_of_the_old_one_is_forgotten_after_1000(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, LATE));
    for (uint32_t index = 1; index < WINDOW; index++) relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, 1));
    CHECK_EQ_U64(test, relguard_patience_ns(guard), 4 * LATE);
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, 1));
    CHECK_EQ_U64(test, relguard_patience_ns(guard), LATE);
}

static relguard *guard_with_a_step_of_each(ctest_t *test, uint64_t step_ns) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, 1, STEP));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, 1, step_ns));
    return guard;
}

static void t_the_middle_time_may_be_4_times_the_old_one(ctest_t *test) {
    relguard *guard = guard_with_a_step_of_each(test, 4 * STEP);
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, WINDOW, STEP));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, 2 * WINDOW, 4 * STEP));
    guard = guard_with_a_step_of_each(test, 4 * STEP + 1);
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, WINDOW, STEP));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, ENOUGH - 2, 4 * STEP + 1));
    relguard_kit_stopped(test, relguard_kit_took(guard, RELGUARD_NEW, 1, 4 * STEP + 1), RELGUARD_SLOW,
                         (relguard_kit_edge){4 * STEP + 1, 4 * STEP});
}

static void t_199_steps_of_the_new_one_are_not_enough(ctest_t *test) {
    relguard *guard = guard_with_a_step_of_each(test, WINDOW * STEP);
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, ENOUGH - 1, STEP));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, ENOUGH - 2, WINDOW * STEP));
    relguard_kit_stopped(test, relguard_kit_took(guard, RELGUARD_NEW, 1, WINDOW * STEP), RELGUARD_SLOW,
                         (relguard_kit_edge){WINDOW * STEP, 4 * STEP});
}

static void t_199_steps_of_the_old_one_are_not_enough(ctest_t *test) {
    relguard *guard = guard_with_a_step_of_each(test, WINDOW * STEP);
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, ENOUGH - 1, WINDOW * STEP));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, ENOUGH - 2, STEP));
    relguard_kit_stopped(test, relguard_kit_took(guard, RELGUARD_OLD, 1, STEP), RELGUARD_SLOW,
                         (relguard_kit_edge){WINDOW * STEP, 4 * STEP});
}

static uint32_t pairs_to_the_stop(relguard *guard) {
    uint32_t pairs = 0;
    while (pairs < 3 * WINDOW && relguard_look(guard, KIT_START_NS).word != RELGUARD_STOP) {
        (void)relguard_kit_took(guard, RELGUARD_OLD, 1, STEP);
        (void)relguard_kit_took(guard, RELGUARD_NEW, 1, WINDOW * STEP);
        pairs++;
    }
    return pairs;
}

static void t_steps_from_before_the_other_side_delay_no_stop(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, 2 * WINDOW, STEP));
    CHECK_EQ_U64(test, pairs_to_the_stop(guard), ENOUGH);
    guard = relguard_kit_guard();
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, 2 * WINDOW, WINDOW * STEP));
    CHECK_EQ_U64(test, pairs_to_the_stop(guard), ENOUGH);
}

static void old_steps(ctest_t *test, relguard *guard, uint32_t times) {
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, times, STEP));
}

static void slow_steps(ctest_t *test, relguard *guard, uint32_t times) {
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, times, 5 * STEP));
}

static void next_step_stops(ctest_t *test, relguard *guard, relguard_side side, uint64_t step_ns) {
    relguard_kit_stopped(test, relguard_kit_took(guard, side, 1, step_ns), RELGUARD_SLOW, (relguard_kit_edge){5 * STEP, 4 * STEP});
}

static relguard *guard_with_a_middle_just_over(ctest_t *test) {
    relguard *guard = guard_with_a_step_of_each(test, STEP);
    old_steps(test, guard, 3 * WINDOW);
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, 3 * WINDOW, STEP));
    slow_steps(test, guard, WINDOW / 2);
    return guard;
}

static void t_a_version_that_becomes_slow_stops_after_1000_steps_of_each_side(ctest_t *test) {
    relguard *guard = guard_with_a_middle_just_over(test);
    old_steps(test, guard, WINDOW);
    slow_steps(test, guard, WINDOW - 2);
    next_step_stops(test, guard, RELGUARD_NEW, 5 * STEP);
    guard = guard_with_a_middle_just_over(test);
    slow_steps(test, guard, 2 * WINDOW);
    old_steps(test, guard, WINDOW - 1);
    next_step_stops(test, guard, RELGUARD_OLD, STEP);
}

static void t_a_middle_that_was_good_once_counts_from_there(ctest_t *test) {
    relguard *guard = guard_with_a_middle_just_over(test);
    old_steps(test, guard, WINDOW);
    slow_steps(test, guard, WINDOW - 2);
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, WINDOW, 5 * STEP));
    old_steps(test, guard, 2 * WINDOW);
    slow_steps(test, guard, WINDOW - 1);
    next_step_stops(test, guard, RELGUARD_NEW, 5 * STEP);
}

static void t_two_seconds_of_silence_hold_and_ten_stop(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, relguard_look(guard, HOLD_NS - 1));
    CHECK_EQ_U64(test, relguard_look(guard, HOLD_NS).word, RELGUARD_HOLD);
    CHECK_EQ_U64(test, relguard_look(guard, HOLD_NS).reason, RELGUARD_SILENT);
    CHECK_EQ_U64(test, relguard_look(guard, HOLD_NS).value, HOLD_NS - KIT_START_NS);
    CHECK_EQ_U64(test, relguard_look(guard, HOLD_NS).limit, HOLD_NS - KIT_START_NS);
    CHECK_EQ_U64(test, relguard_look(guard, STOP_NS - 1).word, RELGUARD_HOLD);
    relguard_kit_stopped(test, relguard_look(guard, STOP_NS), RELGUARD_SILENT,
                         (relguard_kit_edge){STOP_NS - KIT_START_NS, STOP_NS - KIT_START_NS});
}

static void each_sign(ctest_t *test, uint64_t now_ns, relguard_word expected) {
    relguard_row row = {.name = "errors", .side = RELGUARD_NEW};
    CHECK_EQ_U64(test, relguard_alive(relguard_kit_guard(), now_ns).word, expected);
    CHECK_EQ_U64(test, relguard_compared(relguard_kit_guard(), RELGUARD_SAME, now_ns).word, expected);
    CHECK_EQ_U64(test, relguard_waited(relguard_kit_guard(), RELGUARD_NEW, 1, now_ns).word, expected);
    CHECK_EQ_U64(test, relguard_took(relguard_kit_guard(), RELGUARD_NEW, 1, now_ns).word, expected);
    CHECK_EQ_U64(test, relguard_count(relguard_kit_guard(), &row, now_ns).word, expected);
}

static void t_a_sign_ends_a_hold_and_comes_too_late_after_ten_seconds(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    each_sign(test, STOP_NS - 1, RELGUARD_GO_ON);
    each_sign(test, STOP_NS, RELGUARD_STOP);
    guard = relguard_kit_guard();
    relguard_kit_quiet(test, relguard_alive(guard, HOLD_NS));
    relguard_kit_quiet(test, relguard_look(guard, HOLD_NS + (HOLD_NS - KIT_START_NS) - 1));
    CHECK_EQ_U64(test, relguard_look(guard, HOLD_NS + (HOLD_NS - KIT_START_NS)).word, RELGUARD_HOLD);
}

static void t_the_old_version_is_no_sign_of_the_new_one(ctest_t *test) {
    relguard_row row = {.name = "errors", .side = RELGUARD_OLD};
    relguard_row broken = {.name = "", .side = RELGUARD_NEW};
    CHECK_EQ_U64(test, relguard_waited(relguard_kit_guard(), RELGUARD_OLD, 1, HOLD_NS).word, RELGUARD_HOLD);
    CHECK_EQ_U64(test, relguard_took(relguard_kit_guard(), RELGUARD_OLD, 1, HOLD_NS).word, RELGUARD_HOLD);
    CHECK_EQ_U64(test, relguard_count(relguard_kit_guard(), &row, HOLD_NS).word, RELGUARD_HOLD);
    CHECK_EQ_U64(test, relguard_count(relguard_kit_guard(), &broken, HOLD_NS).word, RELGUARD_HOLD);
}

static void t_a_clock_that_goes_back_changes_nothing(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, relguard_alive(guard, HOLD_NS));
    relguard_kit_quiet(test, relguard_alive(guard, KIT_START_NS));
    relguard_kit_quiet(test, relguard_look(guard, HOLD_NS + 1));
}

static relguard *guard_with_small_numbers(void) {
    relguard_rule rule = relguard_usual();
    rule.different_from = 2;
    rule.missing_from = 3;
    rule.late_least_ns = 7;
    rule.late_factor = 150;
    rule.late_last = 2;
    rule.hold_after_ns = 5;
    rule.stop_after_ns = 6;
    rule.slow_last = 3;
    rule.slow_least = 900;
    rule.slow_factor = 150;
    return relguard_kit_guard_with(&rule);
}

static void t_the_numbers_of_answers_are_configuration(ctest_t *test) {
    relguard_kit_quiet(test, compared(guard_with_small_numbers(), RELGUARD_OUTSIDE, 1));
    relguard_kit_stopped(test, compared(guard_with_small_numbers(), RELGUARD_OUTSIDE, 2), RELGUARD_DIFFERENT,
                         (relguard_kit_edge){2, 2});
    relguard_kit_stopped(test, compared(guard_with_small_numbers(), RELGUARD_UNCHANGED, 3), RELGUARD_MISSING,
                         (relguard_kit_edge){3, 3});
}

static void t_the_numbers_of_silence_are_configuration(ctest_t *test) {
    CHECK_EQ_U64(test, relguard_look(guard_with_small_numbers(), KIT_START_NS + 5).word, RELGUARD_HOLD);
    relguard_kit_stopped(test, relguard_look(guard_with_small_numbers(), KIT_START_NS + 6), RELGUARD_SILENT,
                         (relguard_kit_edge){6, 6});
}

static void t_the_numbers_of_late_are_configuration(ctest_t *test) {
    relguard *guard = guard_with_small_numbers();
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, 100));
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, 1));
    CHECK_EQ_U64(test, relguard_patience_ns(guard), 150);
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, 1));
    relguard_kit_stopped(test, waited(guard, RELGUARD_NEW, 8), RELGUARD_LATE, (relguard_kit_edge){8, 7});
}

static void t_the_numbers_of_slow_are_configuration(ctest_t *test) {
    relguard *guard = guard_with_small_numbers();
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, 3, 100));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, 3, 150));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, WINDOW, 151));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, 2, 100));
    relguard_kit_stopped(test, relguard_kit_took(guard, RELGUARD_OLD, 1, 100), RELGUARD_SLOW, (relguard_kit_edge){151, 150});
}

static void t_a_window_has_room_for_1_to_1000(ctest_t *test) {
    relguard_rule rule = relguard_usual();
    relguard *guard;
    rule.slow_last = 0;
    rule.slow_least = 0;
    CHECK_EQ_U64(test, relguard_kit_took(relguard_kit_guard_with(&rule), RELGUARD_NEW, 1, 1).word, RELGUARD_GO_ON);
    rule.slow_last = WINDOW + 1;
    rule.slow_least = WINDOW + 1;
    guard = relguard_kit_guard_with(&rule);
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, 1, 1));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_NEW, 2 * WINDOW, 1));
    relguard_kit_quiet(test, relguard_kit_took(guard, RELGUARD_OLD, 2 * WINDOW, 1));
}

static void t_a_time_too_large_to_multiply_is_no_small_limit(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, waited(guard, RELGUARD_OLD, UINT64_MAX / 2));
    CHECK_EQ_U64(test, relguard_patience_ns(guard), UINT64_MAX);
    relguard_kit_quiet(test, waited(guard, RELGUARD_NEW, UINT64_MAX));
}

static void stop_for(relguard *guard, relguard_reason reason) {
    relguard_sum none = {0, ENOUGH};
    relguard_sum many = {ENOUGH, ENOUGH};
    if (reason == RELGUARD_DIFFERENT) (void)compared(guard, RELGUARD_OUTSIDE, 1);
    if (reason == RELGUARD_MISSING) (void)compared(guard, RELGUARD_UNCHANGED, MISSES);
    if (reason == RELGUARD_DIED) (void)relguard_died(guard);
    if (reason == RELGUARD_LATE) (void)waited(guard, RELGUARD_NEW, LATE + 1);
    if (reason == RELGUARD_SLOW) (void)pairs_to_the_stop(guard);
    if (reason == RELGUARD_WORSE) (void)relguard_kit_count(guard, "errors", none, many);
    if (reason == RELGUARD_SILENT) (void)relguard_look(guard, STOP_NS);
    if (reason == RELGUARD_ASKED) (void)relguard_asked(guard);
}

static void same_stop(ctest_t *test, relguard_answer answer, const relguard_answer *stop) {
    relguard_kit_stopped(test, answer, stop->reason, (relguard_kit_edge){stop->value, stop->limit});
    CHECK_EQ_MEM(test, answer.name, sizeof answer.name, stop->name, sizeof stop->name);
}

static void after_good_answers(ctest_t *test, relguard *guard, const relguard_answer *stop) {
    same_stop(test, compared(guard, RELGUARD_SAME, 1), stop);
    same_stop(test, compared(guard, RELGUARD_CHANGED, 1), stop);
    same_stop(test, waited(guard, RELGUARD_OLD, 10 * LATE), stop);
    same_stop(test, waited(guard, RELGUARD_NEW, 1), stop);
}

static void after_good_figures(ctest_t *test, relguard *guard, const relguard_answer *stop) {
    relguard_sum good = {0, 100 * ENOUGH};
    same_stop(test, relguard_kit_took(guard, RELGUARD_OLD, WINDOW, 100 * STEP), stop);
    same_stop(test, relguard_kit_took(guard, RELGUARD_NEW, WINDOW, 1), stop);
    same_stop(test, relguard_kit_count(guard, "errors", good, good), stop);
}

static void after_anything_else(ctest_t *test, relguard *guard, const relguard_answer *stop) {
    same_stop(test, relguard_alive(guard, HOLD_NS), stop);
    CHECK(test, !relguard_step(guard, NULL, 0));
    same_stop(test, relguard_look(guard, HOLD_NS), stop);
    same_stop(test, relguard_died(guard), stop);
    same_stop(test, relguard_asked(guard), stop);
}

static void t_nothing_outside_can_undo_a_stop(ctest_t *test) {
    for (relguard_reason reason = RELGUARD_DIFFERENT; reason <= RELGUARD_ASKED; reason++) {
        relguard *guard = relguard_kit_guard();
        relguard_answer stop;
        stop_for(guard, reason);
        stop = relguard_look(guard, KIT_START_NS);
        CHECK_EQ_U64(test, stop.reason, reason);
        after_good_answers(test, guard, &stop);
        after_good_figures(test, guard, &stop);
        after_anything_else(test, guard, &stop);
    }
}

static void t_the_guard_has_no_word_for_more(ctest_t *test) {
    CHECK_EQ_U64(test, RELGUARD_WORDS, 3);
    CHECK(test, RELGUARD_GO_ON < RELGUARD_HOLD && RELGUARD_HOLD < RELGUARD_STOP);
    CHECK_EQ_U64(test, relguard_look(relguard_kit_guard(), KIT_START_NS).word, RELGUARD_GO_ON);
    for (relguard_reason reason = RELGUARD_DIFFERENT; reason <= RELGUARD_ASKED; reason++) {
        relguard *guard = relguard_kit_guard();
        stop_for(guard, reason);
        CHECK_EQ_U64(test, relguard_look(guard, KIT_START_NS).word, RELGUARD_STOP);
    }
}

CTEST_SUITE("relguard_stop",
            {"the_first_different_answer_stops", t_the_first_different_answer_stops},
            {"an_unknown_verdict_counts_as_different", t_an_unknown_verdict_counts_as_different},
            {"a_change_that_never_shows_stops_at_20", t_a_change_that_never_shows_stops_at_20},
            {"a_change_that_showed_once_is_not_missing", t_a_change_that_showed_once_is_not_missing},
            {"a_dead_process_stops_the_first_time", t_a_dead_process_stops_the_first_time},
            {"a_request_stops_at_once", t_a_request_stops_at_once},
            {"an_answer_may_wait_50_ms", t_an_answer_may_wait_50_ms},
            {"an_answer_may_wait_4_times_what_the_old_one_needs", t_an_answer_may_wait_4_times_what_the_old_one_needs},
            {"a_slow_wait_of_the_old_one_is_forgotten_after_1000", t_a_slow_wait_of_the_old_one_is_forgotten_after_1000},
            {"the_middle_time_may_be_4_times_the_old_one", t_the_middle_time_may_be_4_times_the_old_one},
            {"199_steps_of_the_new_one_are_not_enough", t_199_steps_of_the_new_one_are_not_enough},
            {"199_steps_of_the_old_one_are_not_enough", t_199_steps_of_the_old_one_are_not_enough},
            {"steps_from_before_the_other_side_delay_no_stop", t_steps_from_before_the_other_side_delay_no_stop},
            {"a_version_that_becomes_slow_stops_after_1000_steps_of_each_side",
             t_a_version_that_becomes_slow_stops_after_1000_steps_of_each_side},
            {"a_middle_that_was_good_once_counts_from_there", t_a_middle_that_was_good_once_counts_from_there},
            {"two_seconds_of_silence_hold_and_ten_stop", t_two_seconds_of_silence_hold_and_ten_stop},
            {"a_sign_ends_a_hold_and_comes_too_late_after_ten_seconds", t_a_sign_ends_a_hold_and_comes_too_late_after_ten_seconds},
            {"the_old_version_is_no_sign_of_the_new_one", t_the_old_version_is_no_sign_of_the_new_one},
            {"a_clock_that_goes_back_changes_nothing", t_a_clock_that_goes_back_changes_nothing},
            {"the_numbers_of_answers_are_configuration", t_the_numbers_of_answers_are_configuration},
            {"the_numbers_of_silence_are_configuration", t_the_numbers_of_silence_are_configuration},
            {"the_numbers_of_late_are_configuration", t_the_numbers_of_late_are_configuration},
            {"the_numbers_of_slow_are_configuration", t_the_numbers_of_slow_are_configuration},
            {"a_window_has_room_for_1_to_1000", t_a_window_has_room_for_1_to_1000},
            {"a_time_too_large_to_multiply_is_no_small_limit", t_a_time_too_large_to_multiply_is_no_small_limit},
            {"nothing_outside_can_undo_a_stop", t_nothing_outside_can_undo_a_stop},
            {"the_guard_has_no_word_for_more", t_the_guard_has_no_word_for_more})
