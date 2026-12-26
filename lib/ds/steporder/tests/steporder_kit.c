#include "lib/ds/steporder/tests/steporder_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct steporder_kit_end_word {
    char letter;
    steporder_state state;
    uint8_t digest;
} steporder_kit_end_word;

static steporder_step g_steps[STEPORDER_STEPS];
static uint32_t g_befores[STEPORDER_KIT_PAIRS];
static steporder_row g_rows[STEPORDER_STEPS];
static uint32_t g_afters[STEPORDER_KIT_PAIRS];
static uint32_t g_heap[STEPORDER_STEPS];
static uint32_t g_work[STEPORDER_STEPS];

steporder_begun steporder_kit_begin(steporder *order, const steporder_kit_row *rows, uint32_t count, const steporder_rule *rule) {
    steporder_graph graph = {.steps = g_steps, .befores = g_befores, .step_count = count};
    steporder_memory memory = {g_rows, g_afters, g_heap, g_work, STEPORDER_KIT_PAIRS};
    for (uint32_t index = 0; index < count; index++) {
        const steporder_kit_row *row = &rows[index];
        g_steps[index] = (steporder_step){.expected_ms = row->expected_ms, .before_first = graph.before_count, .before_count = row->before_count};
        g_steps[index].earlier.bytes[0] = row->earlier;
        g_steps[index].changed = row->changed;
        g_steps[index].first = row->first;
        for (uint32_t place = 0; place < row->before_count; place++) g_befores[graph.before_count + place] = row->befores[place];
        graph.before_count += row->before_count;
    }
    return steporder_begin(order, &graph, &memory, rule);
}

bool steporder_kit_end(steporder *order, uint32_t step, steporder_state state, uint8_t digest) {
    steporder_digest result = {{digest}};
    if (state == STEPORDER_RAN) return steporder_ended(order, step, &result);
    if (state == STEPORDER_FOUND) return steporder_found(order, step, &result);
    return state == STEPORDER_RED ? steporder_failed(order, step) : steporder_dropped(order, step);
}

static const steporder_kit_end_word *word_of(char letter) {
    static const steporder_kit_end_word words[] = {
        {'o', STEPORDER_RAN, 9}, {'s', STEPORDER_RAN, 1}, {'f', STEPORDER_FOUND, 9},
        {'g', STEPORDER_FOUND, 1}, {'r', STEPORDER_RED, 0}, {'d', STEPORDER_NOT_RUN, 0},
    };
    size_t index = 0;
    while (index + 1 < sizeof words / sizeof words[0] && words[index].letter != letter) index++;
    return &words[index];
}

const char *steporder_kit_play(steporder *order, const char *ends) {
    static char given[STEPORDER_KIT_SHOWN + 1];
    uint32_t count = 0;
    uint32_t step;
    while (count < STEPORDER_KIT_SHOWN && steporder_next(order, &step) == STEPORDER_RUN) {
        const steporder_kit_end_word *word = word_of(ends[step]);
        given[count] = "0123456789"[step];
        count++;
        if (!steporder_kit_end(order, step, word->state, word->digest)) break;
    }
    given[count] = '\0';
    return steporder_next(order, &step) == STEPORDER_OVER ? given : "not over";
}

const char *steporder_kit_states(const steporder *order) {
    static char states[STEPORDER_KIT_SHOWN + 1];
    uint32_t count = order->graph.step_count;
    if (count > STEPORDER_KIT_SHOWN) return "too many";
    for (uint32_t step = 0; step < count; step++) states[step] = "wygRFSXN"[order->memory.rows[step].state];
    states[count] = '\0';
    return states;
}

bool steporder_kit_counted(const steporder *order, const steporder_counts *counts) {
    return memcmp(&order->counts, counts, sizeof *counts) == 0;
}
