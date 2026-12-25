#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/steporder/tests/steporder_kit.h"

static const steporder_rule g_one_place = {.places = 1};
static steporder_kit_row g_long[STEPORDER_STEPS];

static void check_refused(ctest_t *test, const steporder_kit_row *rows, uint32_t count, steporder_begun expected) {
    steporder order;
    steporder_begun begun = steporder_kit_begin(&order, rows, count, &g_one_place);
    CHECK_EQ_U64(test, begun.code, expected.code);
    CHECK_EQ_U64(test, begun.step, expected.step);
    CHECK_EQ_U64(test, order.graph.step_count, 0);
}

static void t_a_circle_is_refused(ctest_t *test) {
    static const steporder_kit_row pair[] = {{0}, {.before_count = 1, .befores = {2}}, {.before_count = 1, .befores = {1}}};
    static const steporder_kit_row own[] = {{.before_count = 1, .befores = {0}}};
    static const steporder_kit_row behind[] = {{.before_count = 1, .befores = {1}}, {.before_count = 1, .befores = {2}}, {.before_count = 1, .befores = {1}}};
    check_refused(test, pair, 3, (steporder_begun){STEPORDER_CIRCLE, 1});
    check_refused(test, own, 1, (steporder_begun){STEPORDER_CIRCLE, 0});
    check_refused(test, behind, 3, (steporder_begun){STEPORDER_CIRCLE, 0});
}

static void t_a_bad_before_is_refused(ctest_t *test) {
    static const steporder_kit_row rows[] = {{0}, {.before_count = 1, .befores = {2}}};
    static const steporder_step far_step = {.before_first = UINT32_MAX, .before_count = 2};
    static const steporder_step long_step = {.before_first = 1, .before_count = 2};
    static const uint32_t befores[2] = {0};
    steporder_graph graph = {&far_step, befores, 1, 2};
    steporder_memory memory = {0};
    steporder order;
    check_refused(test, rows, 2, (steporder_begun){STEPORDER_BAD_BEFORE, 1});
    CHECK_EQ_U64(test, steporder_begin(&order, &graph, &memory, &g_one_place).code, STEPORDER_BAD_BEFORE);
    graph.steps = &long_step;
    CHECK_EQ_U64(test, steporder_begin(&order, &graph, &memory, &g_one_place).code, STEPORDER_BAD_BEFORE);
}

static void t_the_other_refusals(ctest_t *test) {
    static const steporder_step steps[3] = {{.changed = true}, {.changed = true, .before_count = 1}, {.changed = true, .before_count = 1}};
    static const uint32_t befores[1] = {0};
    static const steporder_rule no_place = {0};
    steporder_row rows[3];
    uint32_t afters[2];
    uint32_t heap[3];
    uint32_t work[3];
    steporder_graph graph = {steps, befores, STEPORDER_STEPS + 1, 1};
    steporder_memory memory = {rows, afters, heap, work, 1};
    steporder order;
    CHECK_EQ_U64(test, steporder_begin(&order, &graph, &memory, &g_one_place).code, STEPORDER_TOO_MANY);
    graph.step_count = 3;
    CHECK_EQ_U64(test, steporder_begin(&order, &graph, &memory, &no_place).code, STEPORDER_NO_PLACE);
    CHECK_EQ_U64(test, steporder_begin(&order, &graph, &memory, &g_one_place).code, STEPORDER_NO_ROOM);
    memory.after_room = 2;
    CHECK_EQ_U64(test, steporder_begin(&order, &graph, &memory, &g_one_place).code, STEPORDER_SORTED);
    CHECK_EQ_U64(test, rows[0].after_count, 2);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "ooo"), "012");
}

static void t_no_step_at_all(ctest_t *test) {
    steporder_graph graph = {0};
    steporder_memory memory = {0};
    steporder order;
    uint32_t step;
    CHECK_EQ_U64(test, steporder_begin(&order, &graph, &memory, &g_one_place).code, STEPORDER_SORTED);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_OVER);
}

static void t_a_step_named_twice(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.changed = true}, {.changed = true, .before_count = 2, .befores = {0, 0}}};
    steporder order;
    CHECK_EQ_U64(test, steporder_kit_begin(&order, rows, 2, &g_one_place).code, STEPORDER_SORTED);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "oo"), "01");
    CHECK_EQ_STR(test, steporder_kit_states(&order), "RR");
}

static void t_the_longest_chain_fits(ctest_t *test) {
    static const steporder_counts counts = {.not_run = STEPORDER_STEPS - 1, .red = 1};
    steporder order;
    uint32_t step = 9;
    for (uint32_t index = 0; index < STEPORDER_STEPS; index++) {
        g_long[index] = (steporder_kit_row){.expected_ms = UINT32_MAX, .changed = true};
        if (index == 0) continue;
        g_long[index].before_count = 1;
        g_long[index].befores[0] = index - 1;
    }
    CHECK_EQ_U64(test, steporder_kit_begin(&order, g_long, STEPORDER_STEPS, &g_one_place).code, STEPORDER_SORTED);
    CHECK_EQ_U64(test, order.memory.rows[0].chain_ms, UINT64_C(281474976645120));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 0);
    CHECK(test, steporder_failed(&order, 0));
    CHECK(test, steporder_kit_counted(&order, &counts));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_OVER);
}

CTEST_SUITE("steporder_limits", {"a_circle_is_refused", t_a_circle_is_refused}, {"a_bad_before_is_refused", t_a_bad_before_is_refused},
            {"the_other_refusals", t_the_other_refusals}, {"no_step_at_all", t_no_step_at_all}, {"a_step_named_twice", t_a_step_named_twice},
            {"the_longest_chain_fits", t_the_longest_chain_fits})
