#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/buildtimes/tests/buildtimes_kit.h"

enum { EDGES = 4, BUILDS = 32, LOOKS = 6, FAULTS = 10, KEPT = 512, ALL = 600 };

typedef struct edge_row {
    uint32_t first_count;
    uint32_t first_ms;
    uint32_t second_count;
    uint32_t second_ms;
    buildtimes_answer answer;
} edge_row;

typedef struct since_row {
    uint32_t build;
    buildtimes_state state;
    uint32_t share_permille;
    uint64_t since_ms;
} since_row;

static buildtimes_series g_series;

static void begin(void) {
    buildtimes_goal goal = buildtimes_kit_goal();
    buildtimes_begin(&g_series, &goal, 1);
}

static void check_answer(ctest_t *test, const buildtimes_answer *wanted) {
    buildtimes_answer answer = buildtimes_look(&g_series);
    CHECK_EQ_U64(test, answer.state, wanted->state);
    CHECK_EQ_U64(test, answer.count, wanted->count);
    CHECK_EQ_U64(test, answer.share_permille, wanted->share_permille);
    CHECK_EQ_U64(test, answer.middle_ms, wanted->middle_ms);
    CHECK_EQ_U64(test, answer.nine_of_ten_ms, wanted->nine_of_ten_ms);
    CHECK_EQ_U64(test, answer.missed_since_ms, wanted->missed_since_ms);
    CHECK_EQ_U64(test, answer.faults, wanted->faults);
}

static void t_nine_of_ten_is_counted_at_the_edge(ctest_t *test) {
    static const edge_row rows[EDGES] = {
        {18, 100, 2, 101, {0, 0, 20, 900, 100, 100, BUILDTIMES_REACHED}},
        {17, 100, 3, 101, {20, 0, 20, 850, 100, 101, BUILDTIMES_MISSED}},
        {51, 101, 461, 100, {0, 0, 512, 900, 100, 100, BUILDTIMES_REACHED}},
        {52, 101, 460, 100, {20, 0, 512, 898, 100, 101, BUILDTIMES_MISSED}},
    };
    for (uint32_t index = 0; index < EDGES; index++) {
        begin();
        CHECK(test, buildtimes_kit_feed(&g_series, rows[index].first_count, rows[index].first_ms));
        CHECK(test, buildtimes_kit_feed(&g_series, rows[index].second_count, rows[index].second_ms));
        check_answer(test, &rows[index].answer);
    }
}

static void t_few_builds_say_so(ctest_t *test) {
    static const buildtimes_answer few = {.count = 19, .state = BUILDTIMES_TOO_FEW};
    static const buildtimes_answer enough = {0, 0, 20, 1000, 100, 100, BUILDTIMES_REACHED};
    static const buildtimes_answer late = {20, 0, 20, 50, 500, 500, BUILDTIMES_MISSED};
    begin();
    CHECK(test, buildtimes_kit_feed(&g_series, 19, 100));
    check_answer(test, &few);
    CHECK(test, buildtimes_kit_feed(&g_series, 1, 100));
    check_answer(test, &enough);
    begin();
    CHECK(test, buildtimes_kit_feed(&g_series, 19, 500));
    check_answer(test, &few);
    CHECK(test, buildtimes_kit_feed(&g_series, 1, 100));
    check_answer(test, &late);
}

static void t_middle_and_nine_of_ten_are_real_times(ctest_t *test) {
    static const buildtimes_answer even = {0, 0, 20, 1000, 10, 18, BUILDTIMES_REACHED};
    static const buildtimes_answer odd = {0, 0, 21, 1000, 11, 19, BUILDTIMES_REACHED};
    begin();
    for (uint32_t time_ms = 1; time_ms <= 20; time_ms++) CHECK(test, buildtimes_kit_feed(&g_series, 1, time_ms));
    check_answer(test, &even);
    begin();
    for (uint32_t time_ms = 21; time_ms > 0; time_ms--) CHECK(test, buildtimes_kit_feed(&g_series, 1, time_ms));
    check_answer(test, &odd);
}

static void t_only_the_last_512_count(ctest_t *test) {
    static const buildtimes_answer full = {112, 0, 512, 195, 256, 461, BUILDTIMES_MISSED};
    static const buildtimes_answer later = {112, 0, 512, 23, 344, 549, BUILDTIMES_MISSED};
    begin();
    for (uint32_t time_ms = 1; time_ms <= KEPT; time_ms++) CHECK(test, buildtimes_kit_feed(&g_series, 1, time_ms));
    check_answer(test, &full);
    for (uint32_t time_ms = KEPT + 1; time_ms <= ALL; time_ms++) CHECK(test, buildtimes_kit_feed(&g_series, 1, time_ms));
    check_answer(test, &later);
}

static void t_it_says_since_when(ctest_t *test) {
    static const since_row rows[LOOKS] = {
        {20, BUILDTIMES_REACHED, 900, 0}, {21, BUILDTIMES_MISSED, 857, 210}, {29, BUILDTIMES_MISSED, 896, 210},
        {30, BUILDTIMES_REACHED, 900, 0}, {31, BUILDTIMES_MISSED, 870, 310}, {32, BUILDTIMES_MISSED, 843, 310},
    };
    uint32_t next = 0;
    begin();
    for (uint32_t build = 1; build <= BUILDS; build++) {
        bool is_quick = build <= 18 || (build > 21 && build <= 30);
        buildtimes_line line = buildtimes_kit_line(build * UINT64_C(10), is_quick ? 100 : 500);
        buildtimes_answer answer;
        (void)buildtimes_add(&g_series, 1, &line);
        if (rows[next].build != build) continue;
        answer = buildtimes_look(&g_series);
        CHECK_EQ_U64(test, answer.state, rows[next].state);
        CHECK_EQ_U64(test, answer.share_permille, rows[next].share_permille);
        CHECK_EQ_U64(test, answer.missed_since_ms, rows[next].since_ms);
        next++;
    }
    CHECK_EQ_U64(test, next, LOOKS);
}

static void t_a_machine_fault_does_not_make_us_faster(ctest_t *test) {
    static const buildtimes_answer before = {20, 0, 20, 850, 100, 500, BUILDTIMES_MISSED};
    static const buildtimes_answer after = {20, FAULTS, 20, 850, 100, 500, BUILDTIMES_MISSED};
    begin();
    CHECK(test, buildtimes_kit_feed(&g_series, 17, 100));
    CHECK(test, buildtimes_kit_feed(&g_series, 3, 500));
    check_answer(test, &before);
    for (uint32_t index = 0; index < FAULTS; index++) {
        buildtimes_line line = buildtimes_kit_line(30 + index, 1);
        line.fault = true;
        CHECK_EQ_U64(test, buildtimes_add(&g_series, 1, &line), 0);
    }
    check_answer(test, &after);
}

CTEST_SUITE("buildtimes_goal",
            {"nine_of_ten_is_counted_at_the_edge", t_nine_of_ten_is_counted_at_the_edge},
            {"few_builds_say_so", t_few_builds_say_so},
            {"middle_and_nine_of_ten_are_real_times", t_middle_and_nine_of_ten_are_real_times},
            {"only_the_last_512_count", t_only_the_last_512_count},
            {"it_says_since_when", t_it_says_since_when},
            {"a_machine_fault_does_not_make_us_faster", t_a_machine_fault_does_not_make_us_faster})
