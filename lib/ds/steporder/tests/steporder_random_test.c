#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/steporder/tests/steporder_kit.h"
#include "lib/ds/steporder/tests/steporder_plain.h"
#include "lib/sim/simrng/simrng.h"

enum { GRAPHS = 10000, SEED = 1143 };

typedef struct trial {
    simrng_t random;
    steporder_kit_row rows[STEPORDER_KIT_SHOWN];
    uint32_t count;
    steporder_rule rule;
    steporder order;
    steporder_plain plain;
    uint32_t running[STEPORDER_KIT_SHOWN];
    uint32_t running_count;
    uint32_t calls;
    uint32_t steps;
    uint32_t saved;
    steporder_counts total;
} trial;

static trial g_trial;

static uint32_t below(uint32_t most) {
    return simrng_below(&g_trial.random, most) & UINT32_MAX;
}

static uint32_t place_of(uint32_t step, bool mirrored) {
    return mirrored ? g_trial.count - 1 - step : step;
}

static void draw_step(uint32_t step, bool mirrored) {
    steporder_kit_row *row = &g_trial.rows[place_of(step, mirrored)];
    *row = (steporder_kit_row){.expected_ms = below(4)};
    row->changed = below(3) == 0;
    row->first = below(8) == 0;
    row->earlier = below(8) != 0 ? 1 : 0;
    row->before_count = below((step < STEPORDER_KIT_BEFORES ? step : STEPORDER_KIT_BEFORES) + 1);
    for (uint32_t place = 0; place < row->before_count; place++) row->befores[place] = place_of(below(step), mirrored);
}

static void draw_graph(uint32_t graph) {
    g_trial.count = 1 + below(STEPORDER_KIT_SHOWN);
    for (uint32_t step = 0; step < g_trial.count; step++) draw_step(step, graph % 2 == 1);
    g_trial.rule.places = 1 + below(4);
    g_trial.rule.stop_at_red = below(4) == 0;
    g_trial.running_count = 0;
}

static steporder_state state_of(uint32_t way) {
    if (way == 0) return STEPORDER_RED;
    if (way == 1) return STEPORDER_NOT_RUN;
    return way <= 5 ? STEPORDER_FOUND : STEPORDER_RAN;
}

static bool end_one(void) {
    uint32_t place = below(g_trial.running_count);
    uint32_t step = g_trial.running[place];
    steporder_state state = state_of(below(16));
    uint8_t digest = below(2) == 0 ? 1 : 2;
    g_trial.running[place] = g_trial.running[--g_trial.running_count];
    steporder_plain_end(&g_trial.plain, step, state, digest);
    return steporder_kit_end(&g_trial.order, step, state, digest);
}

static void stop_sometimes(void) {
    if (below(64) != 0) return;
    steporder_stop(&g_trial.order);
    steporder_plain_stop(&g_trial.plain);
}

static bool next_agrees(steporder_word *word) {
    uint32_t step = STEPORDER_STEPS;
    uint32_t plain_step = STEPORDER_STEPS;
    *word = steporder_next(&g_trial.order, &step);
    g_trial.calls++;
    if (steporder_plain_next(&g_trial.plain, &plain_step) != *word || step != plain_step) return false;
    if (*word == STEPORDER_RUN) g_trial.running[g_trial.running_count++] = step;
    return *word != STEPORDER_WAIT || g_trial.running_count > 0;
}

static bool play_graph(void) {
    steporder_word word = STEPORDER_WAIT;
    while (word != STEPORDER_OVER) {
        stop_sometimes();
        if (!next_agrees(&word) || !steporder_plain_agrees(&g_trial.plain, &g_trial.order)) return false;
        if (word == STEPORDER_OVER || (word == STEPORDER_RUN && below(2) == 0)) continue;
        if (!end_one() || !steporder_plain_agrees(&g_trial.plain, &g_trial.order)) return false;
    }
    return g_trial.running_count == 0;
}

static bool add_totals(void) {
    const steporder_counts *counts = &g_trial.order.counts;
    bool all_ended = counts->ran + counts->stored + counts->not_run + counts->red == g_trial.count;
    for (uint32_t step = 0; step < g_trial.count; step++) {
        steporder_state state = g_trial.order.memory.rows[step].state;
        all_ended = all_ended && state >= STEPORDER_RAN;
        g_trial.saved += state == STEPORDER_SAVED ? 1u : 0u;
    }
    g_trial.steps += g_trial.count;
    g_trial.total.ran += counts->ran;
    g_trial.total.stored += counts->stored;
    g_trial.total.not_run += counts->not_run;
    g_trial.total.red += counts->red;
    return all_ended;
}

static bool try_graph(uint32_t graph) {
    draw_graph(graph);
    if (steporder_kit_begin(&g_trial.order, g_trial.rows, g_trial.count, &g_trial.rule).code != STEPORDER_SORTED) return false;
    if (steporder_plain_begin(&g_trial.plain, g_trial.rows, g_trial.count, &g_trial.rule).code != STEPORDER_SORTED) return false;
    return play_graph() && add_totals();
}

static void t_every_step_ends_exactly_once(ctest_t *test) {
    simrng_seed(&g_trial.random, SEED);
    for (uint32_t graph = 0; graph < GRAPHS; graph++) CHECK(test, try_graph(graph));
    CHECK_EQ_U64(test, g_trial.steps, 124078);
    CHECK_EQ_U64(test, g_trial.total.ran, 33586);
    CHECK_EQ_U64(test, g_trial.total.stored, 58566);
    CHECK_EQ_U64(test, g_trial.saved, 45212);
    CHECK_EQ_U64(test, g_trial.total.not_run, 28510);
    CHECK_EQ_U64(test, g_trial.total.red, 3416);
    CHECK_EQ_U64(test, g_trial.calls, 90575);
}

CTEST_SUITE("steporder_random", {"every_step_ends_exactly_once", t_every_step_ends_exactly_once})
