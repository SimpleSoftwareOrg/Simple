#include "lib/ds/steporder/steporder.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/steporder/src/steporder_internal.h"

steporder_row *steporder_row_at(const steporder *order, uint32_t step) {
    return &order->memory.rows[step];
}

static uint32_t *count_of(steporder *order, steporder_state state) {
    if (state == STEPORDER_RAN) return &order->counts.ran;
    if (state == STEPORDER_RED) return &order->counts.red;
    return state == STEPORDER_NOT_RUN ? &order->counts.not_run : &order->counts.stored;
}

static void end_step(steporder *order, uint32_t step, steporder_state state, bool same) {
    steporder_row *row = steporder_row_at(order, step);
    row->state = state;
    row->same = same;
    order->ended++;
    *count_of(order, state) += 1u;
    order->memory.work[order->work_count] = step;
    order->work_count++;
}

void steporder_open(steporder *order, uint32_t step) {
    steporder_row *row = steporder_row_at(order, step);
    if (!row->needed) {
        end_step(order, step, STEPORDER_SAVED, true);
        return;
    }
    row->state = STEPORDER_READY;
    steporder_push(order, step);
}

static void tell(steporder *order, const steporder_row *done, uint32_t after) {
    steporder_row *row = steporder_row_at(order, after);
    if (row->state != STEPORDER_WAITING) return;
    if (done->state == STEPORDER_RED || done->state == STEPORDER_NOT_RUN) {
        end_step(order, after, STEPORDER_NOT_RUN, false);
        return;
    }
    if (!done->same) row->needed = true;
    row->waits--;
    if (row->waits == 0) steporder_open(order, after);
}

void steporder_spread(steporder *order) {
    while (order->work_count > 0) {
        const steporder_row *done = steporder_row_at(order, order->memory.work[order->work_count - 1u]);
        order->work_count--;
        for (uint32_t index = 0; index < done->after_count; index++) tell(order, done, order->memory.afters[done->after_first + index]);
    }
}

static bool is_equal(const steporder_digest *left, const steporder_digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

static bool finish(steporder *order, uint32_t step, steporder_state state, const steporder_digest *result) {
    static const steporder_digest none = {0};
    bool same;
    if (step >= order->graph.step_count || steporder_row_at(order, step)->state != STEPORDER_GIVEN) return false;
    same = result != NULL && !is_equal(result, &none) && is_equal(result, &order->graph.steps[step].earlier);
    order->given--;
    end_step(order, step, state, same);
    steporder_spread(order);
    return true;
}

steporder_word steporder_next(steporder *order, uint32_t *step) {
    if (order->ended == order->graph.step_count) return STEPORDER_OVER;
    if (order->ready == 0 || order->given >= order->rule.places) return STEPORDER_WAIT;
    *step = steporder_pop(order);
    steporder_row_at(order, *step)->state = STEPORDER_GIVEN;
    order->given++;
    return STEPORDER_RUN;
}

bool steporder_ended(steporder *order, uint32_t step, const steporder_digest *result) {
    return finish(order, step, STEPORDER_RAN, result);
}

bool steporder_found(steporder *order, uint32_t step, const steporder_digest *result) {
    return finish(order, step, STEPORDER_FOUND, result);
}

bool steporder_failed(steporder *order, uint32_t step) {
    if (!finish(order, step, STEPORDER_RED, NULL)) return false;
    if (order->rule.stop_at_red) steporder_stop(order);
    return true;
}

bool steporder_dropped(steporder *order, uint32_t step) {
    return finish(order, step, STEPORDER_NOT_RUN, NULL);
}

void steporder_stop(steporder *order) {
    order->ready = 0;
    for (uint32_t step = 0; step < order->graph.step_count; step++) {
        steporder_state state = steporder_row_at(order, step)->state;
        if (state == STEPORDER_WAITING || state == STEPORDER_READY) end_step(order, step, STEPORDER_NOT_RUN, false);
    }
    order->work_count = 0;
}
