#include "ctest/ctest.h"
#include "lib/sim/checksim/checksim.h"

enum { FIRST_DRAWS = 1000 };

typedef struct year_figures {
    uint32_t made;
    uint32_t late;
    uint32_t in_production;
} year_figures;

static checksim g_sim;

static void check_year(ctest_t *test, uint32_t seed, year_figures wanted) {
    const checksim_plan plan = {.seed = seed, .draws = FIRST_DRAWS + seed, .limits = checkrule_usual()};
    const checksim_report *report = &g_sim.report;
    checksim_year(&g_sim, &plan);
    CHECK_EQ_U64(test, report->passed_unseen, 0);
    CHECK_EQ_U64(test, report->wrong_moves, 0);
    CHECK_EQ_U64(test, g_sim.checks[CHECKSIM_LATE].back_day, CHECKSIM_LATE_DAY);
    CHECK_EQ_U64(test, report->on_edit + report->late + report->in_production, report->made);
    CHECK_EQ_U64(test, report->made, wanted.made);
    CHECK_EQ_U64(test, report->late, wanted.late);
    CHECK_EQ_U64(test, report->in_production, wanted.in_production);
}

static void t_r5_year_1(ctest_t *test) {
    check_year(test, 1, (year_figures){.made = 594, .late = 1, .in_production = 13});
}

static void t_r5_year_2(ctest_t *test) {
    check_year(test, 2, (year_figures){.made = 632, .late = 0, .in_production = 11});
}

static void t_r5_year_3(ctest_t *test) {
    check_year(test, 3, (year_figures){.made = 573, .late = 2, .in_production = 10});
}

static void t_r5_year_4(ctest_t *test) {
    check_year(test, 4, (year_figures){.made = 582, .late = 1, .in_production = 10});
}

static void t_r5_year_5(ctest_t *test) {
    check_year(test, 5, (year_figures){.made = 549, .late = 1, .in_production = 10});
}

static void t_r5_year_6(ctest_t *test) {
    check_year(test, 6, (year_figures){.made = 618, .late = 0, .in_production = 11});
}

static void t_r5_year_7(ctest_t *test) {
    check_year(test, 7, (year_figures){.made = 603, .late = 1, .in_production = 14});
}

static void t_r5_year_8(ctest_t *test) {
    check_year(test, 8, (year_figures){.made = 591, .late = 1, .in_production = 12});
}

static void t_r5_year_9(ctest_t *test) {
    check_year(test, 9, (year_figures){.made = 621, .late = 1, .in_production = 14});
}

static void t_r5_year_10(ctest_t *test) {
    check_year(test, 10, (year_figures){.made = 618, .late = 1, .in_production = 15});
}

static void t_r5_year_11(ctest_t *test) {
    check_year(test, 11, (year_figures){.made = 614, .late = 0, .in_production = 11});
}

static void t_r5_year_12(ctest_t *test) {
    check_year(test, 12, (year_figures){.made = 554, .late = 1, .in_production = 12});
}

static void t_r5_year_13(ctest_t *test) {
    check_year(test, 13, (year_figures){.made = 614, .late = 1, .in_production = 14});
}

static void t_r5_year_14(ctest_t *test) {
    check_year(test, 14, (year_figures){.made = 607, .late = 1, .in_production = 9});
}

static void t_r5_year_15(ctest_t *test) {
    check_year(test, 15, (year_figures){.made = 556, .late = 1, .in_production = 14});
}

static void t_r5_year_16(ctest_t *test) {
    check_year(test, 16, (year_figures){.made = 590, .late = 1, .in_production = 9});
}

static void t_r5_year_17(ctest_t *test) {
    check_year(test, 17, (year_figures){.made = 589, .late = 1, .in_production = 11});
}

static void t_r5_year_18(ctest_t *test) {
    check_year(test, 18, (year_figures){.made = 578, .late = 1, .in_production = 16});
}

static void t_r5_year_19(ctest_t *test) {
    check_year(test, 19, (year_figures){.made = 599, .late = 1, .in_production = 10});
}

static void t_r5_year_20(ctest_t *test) {
    check_year(test, 20, (year_figures){.made = 621, .late = 2, .in_production = 13});
}

CTEST_SUITE("checksim_many_years",
            {"r5_no_fault_passes_good_unseen_in_year_1", t_r5_year_1},
            {"r5_no_fault_passes_good_unseen_in_year_2", t_r5_year_2},
            {"r5_no_fault_passes_good_unseen_in_year_3", t_r5_year_3},
            {"r5_no_fault_passes_good_unseen_in_year_4", t_r5_year_4},
            {"r5_no_fault_passes_good_unseen_in_year_5", t_r5_year_5},
            {"r5_no_fault_passes_good_unseen_in_year_6", t_r5_year_6},
            {"r5_no_fault_passes_good_unseen_in_year_7", t_r5_year_7},
            {"r5_no_fault_passes_good_unseen_in_year_8", t_r5_year_8},
            {"r5_no_fault_passes_good_unseen_in_year_9", t_r5_year_9},
            {"r5_no_fault_passes_good_unseen_in_year_10", t_r5_year_10},
            {"r5_no_fault_passes_good_unseen_in_year_11", t_r5_year_11},
            {"r5_no_fault_passes_good_unseen_in_year_12", t_r5_year_12},
            {"r5_no_fault_passes_good_unseen_in_year_13", t_r5_year_13},
            {"r5_no_fault_passes_good_unseen_in_year_14", t_r5_year_14},
            {"r5_no_fault_passes_good_unseen_in_year_15", t_r5_year_15},
            {"r5_no_fault_passes_good_unseen_in_year_16", t_r5_year_16},
            {"r5_no_fault_passes_good_unseen_in_year_17", t_r5_year_17},
            {"r5_no_fault_passes_good_unseen_in_year_18", t_r5_year_18},
            {"r5_no_fault_passes_good_unseen_in_year_19", t_r5_year_19},
            {"r5_no_fault_passes_good_unseen_in_year_20", t_r5_year_20})
