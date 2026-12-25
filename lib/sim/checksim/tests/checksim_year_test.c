#include "ctest/ctest.h"
#include "lib/sim/checksim/checksim.h"

enum { DAYS_BEFORE = 100 };

static checksim g_sim;

static checksim_plan plan_of(uint64_t seed, bool everything) {
    return (checksim_plan){.seed = seed, .draws = 1001, .limits = checkrule_usual(), .everything = everything};
}

static void run_year(uint64_t seed, bool everything) {
    const checksim_plan plan = plan_of(seed, everything);
    checksim_year(&g_sim, &plan);
}

static void t_the_same_number_gives_the_same_year(ctest_t *test) {
    static const checksim_report wanted = {1311603977, 190547320, 12578453545767761022u, 146000, 594, 580, 1, 0, 13, 175, 39, 0, 8, 4, 13};
    const checksim_plan other = plan_of(2, false);
    checksim_init(&g_sim, &other);
    while (g_sim.day < DAYS_BEFORE) checksim_day(&g_sim);
    run_year(1, false);
    CHECK_EQ_MEM(test, &g_sim.report, sizeof g_sim.report, &wanted, sizeof wanted);
}

static void t_another_number_gives_another_year(ctest_t *test) {
    run_year(2, false);
    CHECK_EQ_U64(test, g_sim.report.digest, 15104249342937418996u);
    CHECK_EQ_U64(test, g_sim.report.made, 632);
}

static void t_with_everything_always_nothing_is_late(ctest_t *test) {
    run_year(1, true);
    CHECK_EQ_U64(test, g_sim.report.late, 0);
    CHECK_EQ_U64(test, g_sim.report.on_edit, 581);
    CHECK_EQ_U64(test, g_sim.report.in_production, 13);
    CHECK_EQ_U64(test, g_sim.report.to_drawn, 0);
    CHECK_EQ_U64(test, g_sim.report.left_out_ms, 0);
    CHECK_EQ_U64(test, g_sim.report.waited_ms, 1311603977u + 190547320u);
}

static void t_a_fault_from_production_gets_its_guard(ctest_t *test) {
    run_year(1, false);
    CHECK_EQ_U64(test, g_sim.leak_count, 13);
    CHECK_EQ_U64(test, g_sim.report.closed, 13);
    CHECK_EQ_U64(test, g_sim.report.sweeps, 4);
    CHECK_EQ_U64(test, g_sim.book.held, 0);
    for (uint32_t index = 0; index < g_sim.leak_count; index++) {
        const checksim_leak *leak = &g_sim.leaks[index];
        CHECK_EQ_U64(test, g_sim.kinds[leak->corner][leak->kind].sees, 1u << 18);
    }
}

static void t_a_false_alarm_is_counted_by_its_sort(ctest_t *test) {
    run_year(1, false);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_NOISY].false_alarms, 22);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_NOISY].unsteady, 0);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_NOISY].times_back, 3);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_UNSTEADY].false_alarms, 0);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_UNSTEADY].unsteady, 9);
}

static void t_waiting_counts_the_runs_on_edits_only(ctest_t *test) {
    const checksim_plan plan = plan_of(1, false);
    uint64_t waited = 0;
    checksim_init(&g_sim, &plan);
    checksim_day(&g_sim);
    for (uint32_t index = 0; index < CHECKSIM_CHECKS; index++) waited += (uint64_t)g_sim.checks[index].runs * g_sim.checks[index].wait_ms;
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_USELESS].runs, CHECKSIM_EDITS / CHECKSIM_EDITS_BEFORE_GOOD);
    CHECK_EQ_U64(test, g_sim.report.waited_ms, waited);
}

static void t_a_late_fault_was_left_out_on_its_own_edit(ctest_t *test) {
    const checksim_plan plan = plan_of(1, false);
    const checksim_check *check = &g_sim.checks[CHECKSIM_LATE];
    uint32_t left_out;
    checksim_init(&g_sim, &plan);
    while (g_sim.day < CHECKSIM_LATE_DAY - 1) checksim_day(&g_sim);
    left_out = check->left_out;
    CHECK_EQ_U64(test, g_sim.report.late, 0);
    checksim_day(&g_sim);
    CHECK_EQ_U64(test, g_sim.report.late, 1);
    CHECK_EQ_U64(test, check->left_out, left_out + 1u);
    CHECK_EQ_U64(test, check->catches, 0);
}

CTEST_SUITE("checksim_year",
            {"the_same_number_gives_the_same_year", t_the_same_number_gives_the_same_year},
            {"another_number_gives_another_year", t_another_number_gives_another_year},
            {"with_everything_always_nothing_is_late", t_with_everything_always_nothing_is_late},
            {"a_fault_from_production_gets_its_guard", t_a_fault_from_production_gets_its_guard},
            {"a_false_alarm_is_counted_by_its_sort", t_a_false_alarm_is_counted_by_its_sort},
            {"waiting_counts_the_runs_on_edits_only", t_waiting_counts_the_runs_on_edits_only},
            {"a_late_fault_was_left_out_on_its_own_edit", t_a_late_fault_was_left_out_on_its_own_edit})
