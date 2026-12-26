#include "lib/ds/steporder/tests/steporder_plain.h"

#include <stdbool.h>
#include <stdint.h>

static bool has_bad_number(const steporder_kit_row *row, uint32_t count) {
    for (uint32_t place = 0; place < row->before_count; place++) {
        if (row->befores[place] >= count) return true;
    }
    return false;
}

static bool can_open(const steporder_kit_row *row, const bool *opened) {
    for (uint32_t place = 0; place < row->before_count; place++) {
        if (!opened[row->befores[place]]) return false;
    }
    return true;
}

static steporder_begun judge(const steporder_plain *plain) {
    bool opened[STEPORDER_KIT_SHOWN] = {false};
    for (uint32_t step = 0; step < plain->count; step++) {
        if (has_bad_number(&plain->rows[step], plain->count)) return (steporder_begun){STEPORDER_BAD_BEFORE, step};
    }
    for (uint32_t walk = 0; walk < plain->count; walk++) {
        for (uint32_t step = 0; step < plain->count; step++) opened[step] = can_open(&plain->rows[step], opened);
    }
    for (uint32_t step = 0; step < plain->count; step++) {
        if (!opened[step]) return (steporder_begun){STEPORDER_CIRCLE, step};
    }
    return (steporder_begun){STEPORDER_SORTED, 0};
}

static uint64_t own_time(const steporder_kit_row *row) {
    return row->expected_ms > 0 ? row->expected_ms : 1;
}

static void look_back(steporder_plain *plain, uint32_t step) {
    const steporder_kit_row *row = &plain->rows[step];
    for (uint32_t place = 0; place < row->before_count; place++) {
        uint32_t before = row->befores[place];
        uint64_t chain = plain->chains[step] + own_time(&plain->rows[before]);
        if (chain > plain->chains[before]) plain->chains[before] = chain;
        plain->first[before] = plain->first[before] || plain->first[step];
    }
}

static void find_chains(steporder_plain *plain) {
    for (uint32_t step = 0; step < plain->count; step++) {
        plain->chains[step] = own_time(&plain->rows[step]);
        plain->first[step] = plain->rows[step].first;
    }
    for (uint32_t walk = 0; walk < plain->count; walk++) {
        for (uint32_t step = 0; step < plain->count; step++) look_back(plain, step);
    }
}

static steporder_state state_by_rule(const steporder_plain *plain, uint32_t step) {
    const steporder_kit_row *row = &plain->rows[step];
    bool all_ended = true;
    bool all_same = true;
    for (uint32_t place = 0; place < row->before_count; place++) {
        steporder_state state = plain->states[row->befores[place]];
        if (state == STEPORDER_RED || state == STEPORDER_NOT_RUN) return STEPORDER_NOT_RUN;
        all_ended = all_ended && state >= STEPORDER_RAN;
        all_same = all_same && plain->same[row->befores[place]];
    }
    if (!all_ended) return STEPORDER_WAITING;
    return row->changed || row->earlier == 0 || !all_same ? STEPORDER_READY : STEPORDER_SAVED;
}

static bool settle_once(steporder_plain *plain) {
    bool moved = false;
    for (uint32_t step = 0; step < plain->count; step++) {
        if (plain->states[step] != STEPORDER_WAITING) continue;
        plain->states[step] = state_by_rule(plain, step);
        plain->same[step] = plain->states[step] == STEPORDER_SAVED;
        moved = moved || plain->states[step] != STEPORDER_WAITING;
    }
    return moved;
}

static void settle(steporder_plain *plain) {
    bool moved = true;
    while (moved) moved = settle_once(plain);
}

steporder_begun steporder_plain_begin(steporder_plain *plain, const steporder_kit_row *rows, uint32_t count, const steporder_rule *rule) {
    steporder_begun begun;
    *plain = (steporder_plain){.rule = *rule, .count = count};
    for (uint32_t step = 0; step < count; step++) plain->rows[step] = rows[step];
    begun = judge(plain);
    if (begun.code != STEPORDER_SORTED) return begun;
    find_chains(plain);
    settle(plain);
    return begun;
}

static uint32_t count_state(const steporder_plain *plain, steporder_state state) {
    uint32_t count = 0;
    for (uint32_t step = 0; step < plain->count; step++) count += plain->states[step] == state ? 1u : 0u;
    return count;
}

static uint32_t count_open(const steporder_plain *plain) {
    return count_state(plain, STEPORDER_WAITING) + count_state(plain, STEPORDER_READY) + count_state(plain, STEPORDER_GIVEN);
}

static bool is_better(const steporder_plain *plain, uint32_t step, uint32_t best) {
    if (plain->first[step] != plain->first[best]) return plain->first[step];
    return plain->chains[step] > plain->chains[best];
}

steporder_word steporder_plain_next(steporder_plain *plain, uint32_t *step) {
    uint32_t best = plain->count;
    if (count_open(plain) == 0) return STEPORDER_OVER;
    if (count_state(plain, STEPORDER_GIVEN) >= plain->rule.places) return STEPORDER_WAIT;
    for (uint32_t index = 0; index < plain->count; index++) {
        if (plain->states[index] != STEPORDER_READY) continue;
        if (best == plain->count || is_better(plain, index, best)) best = index;
    }
    if (best == plain->count) return STEPORDER_WAIT;
    plain->states[best] = STEPORDER_GIVEN;
    *step = best;
    return STEPORDER_RUN;
}

void steporder_plain_end(steporder_plain *plain, uint32_t step, steporder_state state, uint8_t digest) {
    bool green = state == STEPORDER_RAN || state == STEPORDER_FOUND;
    plain->states[step] = state;
    plain->same[step] = green && digest != 0 && digest == plain->rows[step].earlier;
    settle(plain);
    if (state == STEPORDER_RED && plain->rule.stop_at_red) steporder_plain_stop(plain);
}

void steporder_plain_stop(steporder_plain *plain) {
    for (uint32_t step = 0; step < plain->count; step++) {
        if (plain->states[step] < STEPORDER_GIVEN) plain->states[step] = STEPORDER_NOT_RUN;
    }
}

bool steporder_plain_agrees(const steporder_plain *plain, const steporder *order) {
    steporder_counts counts = {.ran = count_state(plain, STEPORDER_RAN), .red = count_state(plain, STEPORDER_RED)};
    counts.stored = count_state(plain, STEPORDER_FOUND) + count_state(plain, STEPORDER_SAVED);
    counts.not_run = count_state(plain, STEPORDER_NOT_RUN);
    for (uint32_t step = 0; step < plain->count; step++) {
        if (order->memory.rows[step].state != plain->states[step]) return false;
    }
    return steporder_kit_counted(order, &counts);
}
