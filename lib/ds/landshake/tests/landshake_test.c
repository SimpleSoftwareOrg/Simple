#include "lib/ds/landshake/landshake.h"

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"

static landshake_question asked(landshake_counts ahead) {
    return (landshake_question){.change = {2, 5}, .ahead = ahead, .touched = true};
}

static landshake_question asked_slow(landshake_counts ahead, uint32_t run_ms) {
    landshake_question question = asked(ahead);
    question.run_ms = run_ms;
    return question;
}

static landshake_question asked_for(landshake_counts change, landshake_counts ahead) {
    landshake_question question = asked(ahead);
    question.change = change;
    return question;
}

static void is_kind(ctest_t *test, landshake_question question, landshake_kind wanted) {
    CHECK_EQ_U64(test, landshake_next(&question).kind, wanted);
}

static void keeps_counts(ctest_t *test, landshake_question question, landshake_kind wanted) {
    landshake_answer answer = landshake_next(&question);
    CHECK_EQ_U64(test, answer.kind, wanted);
    CHECK_EQ_U64(test, answer.change.reds, question.change.reds);
    CHECK_EQ_U64(test, answer.change.greens, question.change.greens);
    CHECK_EQ_U64(test, answer.ahead.reds, question.ahead.reds);
    CHECK_EQ_U64(test, answer.ahead.greens, question.ahead.greens);
}

static void is_old_both_ways(ctest_t *test, landshake_counts ahead) {
    landshake_question before = asked(ahead);
    landshake_question untouched = asked(ahead);
    before.unsteady_before = true;
    untouched.touched = false;
    is_kind(test, before, LANDSHAKE_OLD);
    is_kind(test, untouched, LANDSHAKE_OLD);
}

static void t_sixty_greens_ahead_are_needed(ctest_t *test) {
    is_kind(test, asked((landshake_counts){0, 0}), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked((landshake_counts){0, 20}), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked((landshake_counts){0, 59}), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked((landshake_counts){0, 60}), LANDSHAKE_NEW_HERE);
    is_kind(test, asked((landshake_counts){0, 61}), LANDSHAKE_NEW_HERE);
}

static void t_a_slow_check_needs_twenty(ctest_t *test) {
    is_kind(test, asked_slow((landshake_counts){0, 19}, 10001), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked_slow((landshake_counts){0, 20}, 10001), LANDSHAKE_NEW_HERE);
    is_kind(test, asked_slow((landshake_counts){0, 20}, 10000), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked_slow((landshake_counts){0, 59}, 10000), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked_slow((landshake_counts){0, 60}, 10000), LANDSHAKE_NEW_HERE);
    is_kind(test, asked_slow((landshake_counts){0, 19}, UINT32_MAX), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked_slow((landshake_counts){0, 20}, UINT32_MAX), LANDSHAKE_NEW_HERE);
}

static void t_an_old_flake_keeps_the_place(ctest_t *test) {
    is_old_both_ways(test, (landshake_counts){0, 60});
    is_old_both_ways(test, (landshake_counts){3, 0});
}

static void t_an_old_flake_needs_no_run(ctest_t *test) {
    is_old_both_ways(test, (landshake_counts){0, 0});
}

static void t_both_answers_ahead_are_old(ctest_t *test) {
    static const landshake_counts ahead[] = {{1, 1}, {1, 59}, {1, 60}, {2, 1}, {3, 1}, {8, 60}};
    for (uint32_t index = 0; index < sizeof ahead / sizeof ahead[0]; index++) is_kind(test, asked(ahead[index]), LANDSHAKE_OLD);
}

static void t_three_reds_ahead_wait(ctest_t *test) {
    is_kind(test, asked((landshake_counts){1, 0}), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked((landshake_counts){2, 0}), LANDSHAKE_RUN_AHEAD);
    is_kind(test, asked((landshake_counts){3, 0}), LANDSHAKE_RED_AHEAD);
    is_kind(test, asked((landshake_counts){8, 0}), LANDSHAKE_RED_AHEAD);
}

static void t_a_new_flake_goes_back_with_its_counts(ctest_t *test) {
    landshake_question question = asked_for((landshake_counts){3, 16}, (landshake_counts){0, 60});
    landshake_answer answer = landshake_next(&question);
    CHECK_EQ_U64(test, answer.kind, LANDSHAKE_NEW_HERE);
    CHECK_EQ_U64(test, answer.change.reds, 3);
    CHECK_EQ_U64(test, answer.change.greens, 16);
    CHECK_EQ_U64(test, answer.ahead.reds, 0);
    CHECK_EQ_U64(test, answer.ahead.greens, 60);
}

static void t_every_answer_has_the_counts(ctest_t *test) {
    keeps_counts(test, asked_for((landshake_counts){4, 7}, (landshake_counts){0, 1}), LANDSHAKE_RUN_AHEAD);
    keeps_counts(test, asked_for((landshake_counts){4, 7}, (landshake_counts){1, 1}), LANDSHAKE_OLD);
    keeps_counts(test, asked_for((landshake_counts){4, 7}, (landshake_counts){3, 0}), LANDSHAKE_RED_AHEAD);
    keeps_counts(test, asked_for((landshake_counts){4, 0}, (landshake_counts){2, 9}), LANDSHAKE_NO_QUESTION);
}

static void t_what_was_not_unsteady_is_no_question(ctest_t *test) {
    landshake_question steady_red = asked_for((landshake_counts){3, 0}, (landshake_counts){0, 60});
    landshake_question before = steady_red;
    landshake_question untouched = steady_red;
    before.unsteady_before = true;
    untouched.touched = false;
    is_kind(test, asked_for((landshake_counts){0, 5}, (landshake_counts){0, 60}), LANDSHAKE_NO_QUESTION);
    is_kind(test, steady_red, LANDSHAKE_NO_QUESTION);
    is_kind(test, asked_for((landshake_counts){0, 0}, (landshake_counts){0, 60}), LANDSHAKE_NO_QUESTION);
    is_kind(test, before, LANDSHAKE_NO_QUESTION);
    is_kind(test, untouched, LANDSHAKE_NO_QUESTION);
    is_kind(test, (landshake_question){0}, LANDSHAKE_NO_QUESTION);
}

static void t_the_largest_counts(ctest_t *test) {
    static const landshake_counts most = {UINT32_MAX, UINT32_MAX};
    is_kind(test, asked_for(most, (landshake_counts){0, UINT32_MAX}), LANDSHAKE_NEW_HERE);
    is_kind(test, asked_for(most, (landshake_counts){UINT32_MAX, 0}), LANDSHAKE_RED_AHEAD);
    is_kind(test, asked_for(most, most), LANDSHAKE_OLD);
}

CTEST_SUITE("landshake",
            {"sixty_greens_ahead_are_needed", t_sixty_greens_ahead_are_needed},
            {"a_slow_check_needs_twenty", t_a_slow_check_needs_twenty},
            {"an_old_flake_keeps_the_place", t_an_old_flake_keeps_the_place},
            {"an_old_flake_needs_no_run", t_an_old_flake_needs_no_run},
            {"both_answers_ahead_are_old", t_both_answers_ahead_are_old},
            {"three_reds_ahead_wait", t_three_reds_ahead_wait},
            {"a_new_flake_goes_back_with_its_counts", t_a_new_flake_goes_back_with_its_counts},
            {"every_answer_has_the_counts", t_every_answer_has_the_counts},
            {"what_was_not_unsteady_is_no_question", t_what_was_not_unsteady_is_no_question},
            {"the_largest_counts", t_the_largest_counts})
