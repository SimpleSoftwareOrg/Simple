#include "ctest/ctest.h"
#include "lib/sim/checksim/checksim.h"

enum { NEW_NOISY = 1980, PROTECTED = 101, WEEK = 7 };

static checksim g_sim;

static void run_until(uint32_t day) {
    const checksim_plan plan = {.seed = 1, .draws = 1001, .limits = checkrule_usual()};
    checksim_init(&g_sim, &plan);
    while (g_sim.day < day) checksim_day(&g_sim);
}

static void t_r2_the_protected_check_never_moved(ctest_t *test) {
    uint32_t count = 0;
    run_until(CHECKSIM_DAYS);
    for (uint32_t index = 0; index < CHECKSIM_CHECKS; index++) {
        const checksim_check *check = &g_sim.checks[index];
        if (check->group == CHECKRULE_NO_GROUP) continue;
        count++;
        CHECK_EQ_U64(test, check->times_drawn, 0);
        CHECK_EQ_U64(test, check->state, CHECKRULE_ALWAYS);
        CHECK_EQ_U64(test, check->left_out, 0);
    }
    CHECK_EQ_U64(test, count, PROTECTED);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_GUARDED].runs, 1460);
}

static void t_r3_nothing_is_rare_before_the_switch(ctest_t *test) {
    run_until(CHECKSIM_SWITCH_DAY - 1);
    CHECK_EQ_U64(test, g_sim.report.to_drawn, 0);
    CHECK_EQ_U64(test, g_sim.report.left_out_ms, 0);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USELESS].runs, 360);
    checksim_day(&g_sim);
    CHECK_EQ_U64(test, g_sim.report.to_drawn, 2);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USELESS].drawn_day, CHECKSIM_SWITCH_DAY);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_LATE].drawn_day, CHECKSIM_SWITCH_DAY);
}

static uint32_t moves_since(uint32_t day) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_sim.report.to_drawn; index++) count += g_sim.moves[index] >= day ? 1u : 0u;
    return count;
}

static void t_r4_at_most_two_a_week_and_none_that_is_useful(ctest_t *test) {
    run_until(CHECKSIM_SWITCH_DAY);
    while (g_sim.day < CHECKSIM_DAYS) {
        checksim_day(&g_sim);
        CHECK(test, moves_since(g_sim.day + 1u - WEEK) <= 2);
    }
    CHECK_EQ_U64(test, g_sim.report.to_drawn, 39);
    CHECK_EQ_U64(test, g_sim.report.wrong_moves, 0);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USEFUL].times_drawn, 0);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USEFUL].catches, 36);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_WEEKLY].times_drawn, 0);
}

static void t_r4_a_rare_check_runs_on_one_edit_in_ten(ctest_t *test) {
    run_until(CHECKSIM_DAYS);
    CHECK_EQ_U64(test, g_sim.report.made, 594);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USELESS].runs, 364 + 118);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USELESS].left_out, 978);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USELESS].share, 100);
}

static void t_r6_the_check_that_catches_on_day_200_is_back_on_day_200(ctest_t *test) {
    const checksim_check *late = &g_sim.checks[CHECKSIM_LATE];
    run_until(CHECKSIM_LATE_DAY - 1);
    CHECK_EQ_U64(test, late->state, CHECKRULE_DRAWN);
    checksim_day(&g_sim);
    CHECK_EQ_U64(test, late->state, CHECKRULE_ALWAYS);
    CHECK_EQ_U64(test, late->back_day, CHECKSIM_LATE_DAY);
    CHECK_EQ_U64(test, late->runs, 408);
}

static void t_r6_a_check_that_came_back_needs_300_new_runs(ctest_t *test) {
    const checksim_check *late = &g_sim.checks[CHECKSIM_LATE];
    run_until(274);
    CHECK_EQ_U64(test, late->state, CHECKRULE_ALWAYS);
    CHECK_EQ_U64(test, late->runs, 704);
    checksim_day(&g_sim);
    CHECK_EQ_U64(test, late->state, CHECKRULE_DRAWN);
    CHECK_EQ_U64(test, late->times_drawn, 2);
}

static void t_r7_nothing_goes_for_good_by_itself(ctest_t *test) {
    run_until(CHECKSIM_DAYS);
    for (uint32_t index = 0; index < CHECKSIM_CHECKS; index++) CHECK(test, g_sim.checks[index].state != CHECKRULE_REMOVED);
}

static void t_r8_the_draws_do_not_follow_from_the_world(ctest_t *test) {
    const checksim_plan other = {.seed = 1, .draws = 1002, .limits = checkrule_usual()};
    checksim_year(&g_sim, &other);
    CHECK_EQ_U64(test, g_sim.report.made, 594);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USELESS].runs, 477);
}

static void t_r12_a_noisy_new_check_stays_a_trial(ctest_t *test) {
    run_until(CHECKSIM_DAYS);
    CHECK_EQ_U64(test, g_sim.checks[NEW_NOISY].state, CHECKRULE_TRIAL);
    CHECK_EQ_U64(test, g_sim.checks[NEW_NOISY].false_alarms, 52);
    for (uint32_t index = NEW_NOISY + 1; index < CHECKSIM_CHECKS; index++) CHECK_EQ_U64(test, g_sim.checks[index].state, CHECKRULE_ALWAYS);
}

CTEST_SUITE("checksim_rules",
            {"r2_the_protected_check_never_moved", t_r2_the_protected_check_never_moved},
            {"r3_nothing_is_rare_before_the_switch", t_r3_nothing_is_rare_before_the_switch},
            {"r4_at_most_two_a_week_and_none_that_is_useful", t_r4_at_most_two_a_week_and_none_that_is_useful},
            {"r4_a_rare_check_runs_on_one_edit_in_ten", t_r4_a_rare_check_runs_on_one_edit_in_ten},
            {"r6_the_check_that_catches_on_day_200_is_back_on_day_200", t_r6_the_check_that_catches_on_day_200_is_back_on_day_200},
            {"r6_a_check_that_came_back_needs_300_new_runs", t_r6_a_check_that_came_back_needs_300_new_runs},
            {"r7_nothing_goes_for_good_by_itself", t_r7_nothing_goes_for_good_by_itself},
            {"r8_the_draws_do_not_follow_from_the_world", t_r8_the_draws_do_not_follow_from_the_world},
            {"r12_a_noisy_new_check_stays_a_trial", t_r12_a_noisy_new_check_stays_a_trial})
