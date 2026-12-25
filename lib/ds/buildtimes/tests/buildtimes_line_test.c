#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/buildtimes/tests/buildtimes_kit.h"

enum { GOALS = BUILDTIMES_START_GOALS, SMALL = 100, TAKES = 9, UNKNOWNS = 6, OTHER_KIND = 9 };

typedef struct take_row {
    buildtimes_line line;
    uint32_t taken;
    uint32_t counts[GOALS];
    uint32_t times_ms[GOALS];
    uint32_t within[GOALS];
} take_row;

static buildtimes_series g_series[GOALS];

static void begin(void) {
    buildtimes_goal goals[GOALS];
    buildtimes_start_goals(1, SMALL, goals);
    buildtimes_begin(g_series, goals, GOALS);
}

static void check_row(ctest_t *test, const take_row *row) {
    begin();
    CHECK_EQ_U64(test, buildtimes_add(g_series, GOALS, &row->line), row->taken);
    for (uint32_t index = 0; index < GOALS; index++) {
        CHECK_EQ_U64(test, g_series[index].count, row->counts[index]);
        CHECK_EQ_U64(test, g_series[index].times_ms[0], row->times_ms[index]);
        CHECK_EQ_U64(test, g_series[index].within, row->within[index]);
        CHECK_EQ_U64(test, g_series[index].faults, 0);
    }
}

static void t_the_start_goals(ctest_t *test) {
    static const buildtimes_goal wanted[GOALS] = {
        {7, BUILDTIMES_FOLDER, BUILDTIMES_WAITED, 0, 2000},    {7, BUILDTIMES_FOLDER, BUILDTIMES_FIRST_RED, 0, 20000},
        {7, BUILDTIMES_LATEST, BUILDTIMES_GREEN, 100, 180000}, {7, BUILDTIMES_LATEST, BUILDTIMES_GREEN, 0, 600000},
        {7, BUILDTIMES_GOOD, BUILDTIMES_ENDED, 0, 600000},
    };
    buildtimes_goal goals[GOALS];
    buildtimes_start_goals(7, SMALL, goals);
    for (uint32_t index = 0; index < GOALS; index++) {
        CHECK_EQ_U64(test, goals[index].project, wanted[index].project);
        CHECK_EQ_U64(test, goals[index].kind, wanted[index].kind);
        CHECK_EQ_U64(test, goals[index].figure, wanted[index].figure);
        CHECK_EQ_U64(test, goals[index].targets_most, wanted[index].targets_most);
        CHECK_EQ_U64(test, goals[index].within_ms, wanted[index].within_ms);
    }
}

static void t_each_goal_takes_its_builds(ctest_t *test) {
    static const take_row rows[TAKES] = {
        {{1, 1, BUILDTIMES_FOLDER, 1, 300, 0, 1700, false}, 1, {1, 0, 0, 0, 0}, {300, 0, 0, 0, 0}, {1, 0, 0, 0, 0}},
        {{1, 1, BUILDTIMES_FOLDER, 1, 300, 1200, 1700, false}, 2, {1, 1, 0, 0, 0}, {300, 1500, 0, 0, 0}, {1, 1, 0, 0, 0}},
        {{1, 1, BUILDTIMES_LATEST, 100, 900, 0, 70000, false}, 2, {0, 0, 1, 1, 0}, {0, 0, 70900, 70900, 0}, {0, 0, 1, 1, 0}},
        {{1, 1, BUILDTIMES_LATEST, 101, 900, 0, 70000, false}, 1, {0, 0, 0, 1, 0}, {0, 0, 0, 70900, 0}, {0, 0, 0, 1, 0}},
        {{1, 1, BUILDTIMES_LATEST, 0, 900, 0, 70000, false}, 2, {0, 0, 1, 1, 0}, {0, 0, 70900, 70900, 0}, {0, 0, 1, 1, 0}},
        {{1, 1, BUILDTIMES_LATEST, 5, 900, 5, 70000, false}, 0, {0}, {0}, {0}},
        {{1, 1, BUILDTIMES_GOOD, 9000, 50, 200000, 600000, false}, 1, {0, 0, 0, 0, 1}, {0, 0, 0, 0, 600050}, {0}},
        {{1, 2, BUILDTIMES_FOLDER, 1, 300, 1200, 1700, false}, 0, {0}, {0}, {0}},
        {{1, 1, OTHER_KIND, 1, 300, 1200, 1700, false}, 0, {0}, {0}, {0}},
    };
    for (uint32_t index = 0; index < TAKES; index++) check_row(test, &rows[index]);
}

static void t_what_is_not_known_is_left_out(ctest_t *test) {
    static const take_row rows[UNKNOWNS] = {
        {{1, 1, BUILDTIMES_FOLDER, 1, 5, UINT32_MAX, 9, false}, 1, {1, 0, 0, 0, 0}, {5, 0, 0, 0, 0}, {1, 0, 0, 0, 0}},
        {{1, 1, BUILDTIMES_FOLDER, 1, UINT32_MAX, 0, 9, false}, 0, {0}, {0}, {0}},
        {{1, 1, BUILDTIMES_LATEST, 1, 1, 0, UINT32_MAX, false}, 0, {0}, {0}, {0}},
        {{1, 1, BUILDTIMES_LATEST, 1, 1, UINT32_MAX, 9, false}, 0, {0}, {0}, {0}},
        {{1, 1, BUILDTIMES_GOOD, 1, 1, 9, UINT32_MAX, false}, 0, {0}, {0}, {0}},
        {{1, 1, BUILDTIMES_GOOD, 1, UINT32_MAX, UINT32_MAX, UINT32_MAX, false}, 0, {0}, {0}, {0}},
    };
    for (uint32_t index = 0; index < UNKNOWNS; index++) check_row(test, &rows[index]);
}

static void t_without_a_known_wait_the_build_alone_counts(ctest_t *test) {
    static const take_row rows[] = {
        {{1, 1, BUILDTIMES_FOLDER, 1, UINT32_MAX, 1200, 1700, false}, 1, {0, 1, 0, 0, 0}, {0, 1200, 0, 0, 0}, {0, 1, 0, 0, 0}},
        {{1, 1, BUILDTIMES_LATEST, 1, UINT32_MAX, 0, 70000, false}, 2, {0, 0, 1, 1, 0}, {0, 0, 70000, 70000, 0}, {0, 0, 1, 1, 0}},
        {{1, 1, BUILDTIMES_GOOD, 1, UINT32_MAX, 5, 600000, false}, 1, {0, 0, 0, 0, 1}, {0, 0, 0, 0, 600000}, {0, 0, 0, 0, 1}},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_row(test, &rows[index]);
}

static void t_a_long_time_does_not_wrap(ctest_t *test) {
    buildtimes_goal goal = buildtimes_kit_goal();
    buildtimes_line line = buildtimes_kit_line(1, 1);
    buildtimes_begin(g_series, &goal, 1);
    line.waited_ms = UINT32_MAX - 1;
    CHECK_EQ_U64(test, buildtimes_add(g_series, 1, &line), 1);
    line.ended_ms = 2;
    CHECK_EQ_U64(test, buildtimes_add(g_series, 1, &line), 1);
    CHECK_EQ_U64(test, g_series[0].times_ms[0], UINT32_MAX);
    CHECK_EQ_U64(test, g_series[0].times_ms[1], UINT32_MAX);
    CHECK_EQ_U64(test, g_series[0].within, 0);
}

static void t_a_fault_is_counted_where_it_belongs(ctest_t *test) {
    static const uint32_t faults[GOALS] = {0, 0, 1, 1, 0};
    buildtimes_line line = {.at_ms = 1, .project = 1, .kind = BUILDTIMES_LATEST, .targets = 3, .fault = true};
    begin();
    CHECK_EQ_U64(test, buildtimes_add(g_series, GOALS, &line), 0);
    for (uint32_t index = 0; index < GOALS; index++) {
        CHECK_EQ_U64(test, g_series[index].faults, faults[index]);
        CHECK_EQ_U64(test, g_series[index].count, 0);
    }
}

static void t_no_goals_at_all(ctest_t *test) {
    buildtimes_line line = buildtimes_kit_line(1, 1);
    buildtimes_begin(NULL, NULL, 0);
    CHECK_EQ_U64(test, buildtimes_add(NULL, 0, &line), 0);
}

CTEST_SUITE("buildtimes_line",
            {"the_start_goals", t_the_start_goals},
            {"each_goal_takes_its_builds", t_each_goal_takes_its_builds},
            {"what_is_not_known_is_left_out", t_what_is_not_known_is_left_out},
            {"without_a_known_wait_the_build_alone_counts", t_without_a_known_wait_the_build_alone_counts},
            {"a_long_time_does_not_wrap", t_a_long_time_does_not_wrap},
            {"a_fault_is_counted_where_it_belongs", t_a_fault_is_counted_where_it_belongs},
            {"no_goals_at_all", t_no_goals_at_all})
