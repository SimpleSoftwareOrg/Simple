#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/steporder/tests/steporder_kit.h"

static const steporder_rule g_one_place = {.places = 1};

static void t_the_changed_folder_comes_first(ctest_t *test) {
    static const steporder_kit_row rows[] = {
        {.expected_ms = 1000, .changed = true},
        {.expected_ms = 1000, .changed = true, .before_count = 1, .befores = {0}},
        {.expected_ms = 10, .changed = true},
        {.expected_ms = 10, .changed = true, .before_count = 1, .befores = {2}, .first = true},
        {.expected_ms = 10, .changed = true, .before_count = 1, .befores = {2}, .first = true},
    };
    steporder order;
    CHECK_EQ_U64(test, steporder_kit_begin(&order, rows, 5, &g_one_place).code, STEPORDER_SORTED);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "ooooo"), "23401");
    CHECK_EQ_STR(test, steporder_kit_states(&order), "RRRRR");
}

static void t_then_the_longest_chain(ctest_t *test) {
    static const steporder_kit_row rows[] = {
        {.expected_ms = 5, .changed = true},
        {.expected_ms = 3, .changed = true},
        {.expected_ms = 3, .changed = true, .before_count = 1, .befores = {1}},
    };
    steporder order;
    (void)steporder_kit_begin(&order, rows, 3, &g_one_place);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "ooo"), "102");
}

static void t_equal_chains_go_by_number(ctest_t *test) {
    static const steporder_kit_row rows[] = {
        {.expected_ms = 5, .changed = true},
        {.expected_ms = 5, .changed = true},
        {.expected_ms = 5, .changed = true},
    };
    steporder order;
    (void)steporder_kit_begin(&order, rows, 3, &g_one_place);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "ooo"), "012");
}

static void t_an_unknown_time_counts_as_one(ctest_t *test) {
    static const steporder_kit_row rows[] = {
        {.changed = true},
        {.changed = true},
        {.changed = true, .before_count = 1, .befores = {1}},
    };
    steporder order;
    (void)steporder_kit_begin(&order, rows, 3, &g_one_place);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "ooo"), "102");
}

static void t_there_are_never_more_than_the_places(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.changed = true}, {.changed = true}, {.changed = true}, {.changed = true}, {.changed = true}};
    static const steporder_rule two_places = {.places = 2};
    steporder order;
    uint32_t step = 9;
    (void)steporder_kit_begin(&order, rows, 5, &two_places);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 0);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 1);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_WAIT);
    CHECK_EQ_U64(test, step, 1);
    CHECK(test, steporder_kit_end(&order, 0, STEPORDER_RAN, 9));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 2);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_WAIT);
}

static void t_a_follower_waits_for_a_running_step(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.changed = true}, {.changed = true, .before_count = 1, .befores = {0}}};
    static const steporder_rule three_places = {.places = 3};
    steporder order;
    uint32_t step = 9;
    (void)steporder_kit_begin(&order, rows, 2, &three_places);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 0);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_WAIT);
    CHECK(test, steporder_kit_end(&order, 0, STEPORDER_RAN, 9));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 1);
    CHECK(test, steporder_kit_end(&order, 1, STEPORDER_RAN, 9));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_OVER);
    CHECK_EQ_U64(test, step, 1);
}

CTEST_SUITE("steporder_order", {"the_changed_folder_comes_first", t_the_changed_folder_comes_first},
            {"then_the_longest_chain", t_then_the_longest_chain}, {"equal_chains_go_by_number", t_equal_chains_go_by_number},
            {"an_unknown_time_counts_as_one", t_an_unknown_time_counts_as_one},
            {"there_are_never_more_than_the_places", t_there_are_never_more_than_the_places},
            {"a_follower_waits_for_a_running_step", t_a_follower_waits_for_a_running_step})
