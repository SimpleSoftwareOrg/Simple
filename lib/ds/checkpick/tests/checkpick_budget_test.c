#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkpick/checkpick.h"
#include "lib/ds/checkpick/tests/checkpick_kit.h"

enum { MUST = 4, REAL = 3, TRIALS = 3, STATES = 6, BUDGETS = 5, WHOLE = 1000 };

static checkpick_check g_full[CHECKPICK_MOST + 1];

static void t_a_must_check_runs_over_any_budget(ctest_t *test) {
    static const uint32_t budgets[BUDGETS] = {0, 1, WHOLE - 1, WHOLE, UINT32_MAX};
    checkpick_check checks[MUST] = {
        checkpick_kit_check(1, CHECKRULE_ALWAYS, 100), checkpick_kit_check(2, CHECKRULE_ALWAYS, 200),
        checkpick_kit_check(3, CHECKRULE_DRAWN, 300), checkpick_kit_check(4, CHECKRULE_TRIAL, 400)};
    checks[2].is_protected = true;
    checks[2].share = 0;
    checks[3].is_protected = true;
    for (uint32_t index = 0; index < BUDGETS; index++) {
        const checkpick_answer *answer = checkpick_kit_choose(checks, MUST, budgets[index], 0);
        CHECK_EQ_U64(test, answer->picked, MUST);
        CHECK_EQ_U64(test, answer->left_out, 0);
        CHECK_EQ_U64(test, answer->expected_ms, WHOLE);
        CHECK(test, answer->over_budget == (budgets[index] < WHOLE));
        for (uint32_t row = 0; row < MUST; row++) CHECK(test, checkpick_kit_says(answer, row, row, CHECKPICK_ALWAYS));
    }
}

static void t_a_drawn_check_runs_over_the_budget_too(ctest_t *test) {
    checkpick_check check = checkpick_kit_check(1, CHECKRULE_DRAWN, 10);
    const checkpick_answer *answer = NULL;
    check.share = CHECKPICK_KIT_EVERY;
    answer = checkpick_kit_choose(&check, 1, 9, 0);
    CHECK_EQ_U64(test, answer->picked, 1);
    CHECK(test, checkpick_kit_says(answer, 0, 0, CHECKPICK_DRAWN));
    CHECK(test, answer->over_budget);
}

static void t_an_unknown_state_runs(ctest_t *test) {
    for (uint32_t state = 0; state < STATES; state++) {
        checkpick_check check = checkpick_kit_check(1, (checkrule_state)state, 1);
        bool known = state >= CHECKRULE_TRIAL && state <= CHECKRULE_REMOVED;
        check.share = 0;
        if (known && state != CHECKRULE_ALWAYS) continue;
        CHECK(test, checkpick_kit_says(checkpick_kit_choose(&check, 1, 0, 0), 0, 0, CHECKPICK_ALWAYS));
    }
}

static void t_a_removed_check_stays_out(ctest_t *test) {
    checkpick_check check = checkpick_kit_check(1, CHECKRULE_REMOVED, 1);
    for (uint32_t turn = 0; turn < 2; turn++) {
        const checkpick_answer *answer = checkpick_kit_choose(&check, 1, WHOLE, 0);
        CHECK_EQ_U64(test, answer->picked, 0);
        CHECK_EQ_U64(test, answer->left_out, 1);
        CHECK_EQ_U64(test, answer->expected_ms, 0);
        CHECK(test, checkpick_kit_says(answer, 0, 0, CHECKPICK_REMOVED));
        check.is_protected = true;
    }
}

static uint32_t trials_that_fit(uint32_t budget) {
    return (budget >= 601 ? 1u : 0u) + (budget >= 603 ? 1u : 0u) + (budget >= 606 ? 1u : 0u);
}

static void t_a_trial_never_pushes_out_a_real_check(ctest_t *test) {
    checkpick_check checks[TRIALS + REAL] = {
        checkpick_kit_check(1, CHECKRULE_TRIAL, 1),    checkpick_kit_check(2, CHECKRULE_TRIAL, 2),
        checkpick_kit_check(3, CHECKRULE_TRIAL, 3),    checkpick_kit_check(4, CHECKRULE_ALWAYS, 100),
        checkpick_kit_check(5, CHECKRULE_ALWAYS, 200), checkpick_kit_check(6, CHECKRULE_DRAWN, 300)};
    checks[5].share = CHECKPICK_KIT_EVERY;
    for (uint32_t budget = 0; budget < WHOLE; budget++) {
        const checkpick_answer *answer = checkpick_kit_choose(checks, TRIALS + REAL, budget, 0);
        CHECK(test, answer->over_budget == (budget < 600));
        CHECK_EQ_U64(test, answer->picked, REAL + trials_that_fit(budget));
        for (uint32_t place = 0; place < REAL; place++) CHECK_EQ_U64(test, answer->picks[place].row, TRIALS + place);
    }
}

static void t_a_trial_needs_room_to_the_millisecond(ctest_t *test) {
    checkpick_check checks[2] = {checkpick_kit_check(1, CHECKRULE_TRIAL, 5), checkpick_kit_check(2, CHECKRULE_ALWAYS, 5)};
    const checkpick_answer *answer = checkpick_kit_choose(checks, 2, 9, 0);
    CHECK_EQ_U64(test, answer->picked, 1);
    CHECK_EQ_U64(test, answer->left_out, 1);
    CHECK_EQ_U64(test, answer->expected_ms, 5);
    CHECK(test, checkpick_kit_says(answer, 1, 0, CHECKPICK_NO_ROOM));
    answer = checkpick_kit_choose(checks, 2, 10, 0);
    CHECK_EQ_U64(test, answer->picked, 2);
    CHECK_EQ_U64(test, answer->expected_ms, 10);
    CHECK(test, checkpick_kit_says(answer, 1, 0, CHECKPICK_TRIAL));
    CHECK(test, !answer->over_budget);
}

static void t_a_smaller_trial_takes_the_room_that_is_left(ctest_t *test) {
    checkpick_check checks[TRIALS] = {checkpick_kit_check(1, CHECKRULE_TRIAL, 60), checkpick_kit_check(2, CHECKRULE_TRIAL, 50),
                                      checkpick_kit_check(3, CHECKRULE_TRIAL, 40)};
    const checkpick_answer *answer = NULL;
    checks[0].chance = 9000;
    checks[1].chance = 6000;
    answer = checkpick_kit_choose(checks, TRIALS, 100, 0);
    CHECK_EQ_U64(test, answer->picked, 2);
    CHECK_EQ_U64(test, answer->expected_ms, 100);
    CHECK(test, checkpick_kit_says(answer, 0, 0, CHECKPICK_TRIAL));
    CHECK(test, checkpick_kit_says(answer, 1, 2, CHECKPICK_TRIAL));
    CHECK(test, checkpick_kit_says(answer, 2, 1, CHECKPICK_NO_ROOM));
}

static void t_a_trial_without_a_known_time_does_not_run(ctest_t *test) {
    checkpick_check check = checkpick_kit_check(1, CHECKRULE_TRIAL, 0);
    CHECK(test, checkpick_kit_says(checkpick_kit_choose(&check, 1, UINT32_MAX, 0), 0, 0, CHECKPICK_NO_ROOM));
}

static void t_4096_checks_fit_and_one_more_is_refused(ctest_t *test) {
    checkpick_question question = {.checks = g_full, .count = CHECKPICK_MOST + 1, .budget_ms = 1};
    static checkpick_answer answer = {.expected_ms = 1, .picked = 1, .left_out = 1, .over_budget = true};
    for (uint32_t row = 0; row <= CHECKPICK_MOST; row++) g_full[row] = checkpick_kit_check(row, CHECKRULE_ALWAYS, UINT32_MAX);
    CHECK(test, !checkpick_choose(&question, &answer));
    CHECK_EQ_U64(test, answer.picked + answer.left_out + answer.expected_ms, 0);
    CHECK(test, !answer.over_budget);
    question.count--;
    CHECK(test, checkpick_choose(&question, &answer));
    CHECK_EQ_U64(test, answer.picked, CHECKPICK_MOST);
    CHECK_EQ_U64(test, answer.expected_ms, (uint64_t)CHECKPICK_MOST * UINT32_MAX);
}

static void t_no_check_is_no_pick(ctest_t *test) {
    const checkpick_answer *answer = checkpick_kit_choose(NULL, 0, 0, 0);
    CHECK(test, answer != NULL);
    CHECK_EQ_U64(test, answer->picked + answer->left_out + answer->expected_ms, 0);
    CHECK(test, !answer->over_budget);
}

CTEST_SUITE("checkpick_budget",
            {"a_must_check_runs_over_any_budget", t_a_must_check_runs_over_any_budget},
            {"a_drawn_check_runs_over_the_budget_too", t_a_drawn_check_runs_over_the_budget_too},
            {"an_unknown_state_runs", t_an_unknown_state_runs},
            {"a_removed_check_stays_out", t_a_removed_check_stays_out},
            {"a_trial_never_pushes_out_a_real_check", t_a_trial_never_pushes_out_a_real_check},
            {"a_trial_needs_room_to_the_millisecond", t_a_trial_needs_room_to_the_millisecond},
            {"a_smaller_trial_takes_the_room_that_is_left", t_a_smaller_trial_takes_the_room_that_is_left},
            {"a_trial_without_a_known_time_does_not_run", t_a_trial_without_a_known_time_does_not_run},
            {"4096_checks_fit_and_one_more_is_refused", t_4096_checks_fit_and_one_more_is_refused},
            {"no_check_is_no_pick", t_no_check_is_no_pick})
