#include "ctest/ctest.h"
#include "drafting_history_helpers.h"

static void t_history_with_a_route_part_1(ctest_t *test) {
    history_part_start(test, true, 0u, HISTORY_FIRST_END);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1u);
    CHECK_EQ_U64(test, drafting_bench_total(), 1u);
    CHECK(test, history_matches_full(true, HISTORY_FIRST_END));
}

static void t_history_with_a_route_part_2(ctest_t *test) {
    history_part_start(test, true, HISTORY_FIRST_END, HISTORY_SECOND_END);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 0u);
    CHECK_EQ_U64(test, drafting_bench_total(), 0u);
    CHECK(test, history_matches_full(true, HISTORY_SECOND_END));
}

static void t_history_with_a_route_part_3(ctest_t *test) {
    history_part_start(test, true, HISTORY_SECOND_END, HISTORY_THIRD_END);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 0u);
    CHECK_EQ_U64(test, drafting_bench_total(), 0u);
    CHECK(test, history_matches_full(true, HISTORY_THIRD_END));
}

static void t_history_with_a_route_part_4(ctest_t *test) {
    history_part_start(test, true, HISTORY_THIRD_END, HISTORY_EVENTS);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 0u);
    CHECK_EQ_U64(test, drafting_bench_total(), 0u);
    CHECK_EQ_U64(test, history_ticks(5), 4u);
    CHECK(test, history_matches_full(true, HISTORY_EVENTS));
}

CTEST_SUITE("drafting_history_route",
            {"history_with_a_route_part_1", t_history_with_a_route_part_1},
            {"history_with_a_route_part_2", t_history_with_a_route_part_2},
            {"history_with_a_route_part_3", t_history_with_a_route_part_3},
            {"history_with_a_route_part_4", t_history_with_a_route_part_4})
