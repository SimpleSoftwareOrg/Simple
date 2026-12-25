#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/steporder/src/steporder_internal.h"
#include "lib/ds/steporder/steporder.h"

static bool has_sound_befores(const steporder_graph *graph, const steporder_step *step) {
    if (step->before_first > graph->before_count || step->before_count > graph->before_count - step->before_first) return false;
    for (uint32_t index = 0; index < step->before_count; index++) {
        if (graph->befores[step->before_first + index] >= graph->step_count) return false;
    }
    return true;
}

static steporder_begun check(const steporder *order) {
    const steporder_graph *graph = &order->graph;
    uint64_t pairs = 0;
    if (graph->step_count > STEPORDER_STEPS) return (steporder_begun){.code = STEPORDER_TOO_MANY};
    if (order->rule.places == 0) return (steporder_begun){.code = STEPORDER_NO_PLACE};
    for (uint32_t step = 0; step < graph->step_count; step++) {
        if (!has_sound_befores(graph, &graph->steps[step])) return (steporder_begun){STEPORDER_BAD_BEFORE, step};
        pairs += graph->steps[step].before_count;
    }
    return (steporder_begun){.code = pairs > order->memory.after_room ? STEPORDER_NO_ROOM : STEPORDER_SORTED};
}

static bool has_earlier(const steporder_step *step) {
    static const steporder_digest none = {0};
    return memcmp(step->earlier.bytes, none.bytes, sizeof none.bytes) != 0;
}

static void fill_rows(const steporder *order) {
    for (uint32_t index = 0; index < order->graph.step_count; index++) {
        const steporder_step *step = &order->graph.steps[index];
        bool needed = step->changed || !has_earlier(step);
        *steporder_row_at(order, index) = (steporder_row){.waits = step->before_count, .first = step->first, .needed = needed};
    }
}

static void count_afters(const steporder *order) {
    uint32_t sum = 0;
    for (uint32_t index = 0; index < order->graph.step_count; index++) {
        const steporder_step *step = &order->graph.steps[index];
        for (uint32_t place = 0; place < step->before_count; place++) steporder_row_at(order, order->graph.befores[step->before_first + place])->after_count++;
    }
    for (uint32_t index = 0; index < order->graph.step_count; index++) {
        steporder_row *row = steporder_row_at(order, index);
        row->after_first = sum;
        sum += row->after_count;
        row->after_count = 0;
    }
}

static void enter_afters(const steporder *order) {
    for (uint32_t index = 0; index < order->graph.step_count; index++) {
        const steporder_step *step = &order->graph.steps[index];
        for (uint32_t place = 0; place < step->before_count; place++) {
            steporder_row *row = steporder_row_at(order, order->graph.befores[step->before_first + place]);
            order->memory.afters[row->after_first + row->after_count] = index;
            row->after_count++;
        }
    }
}

static void add_free_step(steporder *order, uint32_t step) {
    if (steporder_row_at(order, step)->waits != 0) return;
    order->memory.work[order->work_count] = step;
    order->work_count++;
}

static void make_line(steporder *order) {
    for (uint32_t step = 0; step < order->graph.step_count; step++) add_free_step(order, step);
    for (uint32_t place = 0; place < order->work_count; place++) {
        const steporder_row *row = steporder_row_at(order, order->memory.work[place]);
        for (uint32_t index = 0; index < row->after_count; index++) {
            uint32_t after = order->memory.afters[row->after_first + index];
            steporder_row_at(order, after)->waits--;
            add_free_step(order, after);
        }
    }
}

static steporder_begun find_circle(const steporder *order) {
    uint32_t step = 0;
    if (order->work_count == order->graph.step_count) return (steporder_begun){.code = STEPORDER_SORTED};
    while (steporder_row_at(order, step)->waits == 0) step++;
    return (steporder_begun){STEPORDER_CIRCLE, step};
}

static void set_chain(const steporder *order, uint32_t step) {
    const steporder_step *own = &order->graph.steps[step];
    steporder_row *row = steporder_row_at(order, step);
    uint64_t longest = 0;
    for (uint32_t index = 0; index < row->after_count; index++) {
        const steporder_row *after = steporder_row_at(order, order->memory.afters[row->after_first + index]);
        if (after->chain_ms > longest) longest = after->chain_ms;
        if (after->first) row->first = true;
    }
    row->chain_ms = longest + (own->expected_ms == 0 ? 1u : own->expected_ms);
    row->waits = own->before_count;
}

static steporder_begun sort(steporder *order) {
    steporder_begun begun;
    fill_rows(order);
    count_afters(order);
    enter_afters(order);
    make_line(order);
    begun = find_circle(order);
    if (begun.code != STEPORDER_SORTED) return begun;
    while (order->work_count > 0) {
        order->work_count--;
        set_chain(order, order->memory.work[order->work_count]);
    }
    return begun;
}

static void open_free_steps(steporder *order) {
    for (uint32_t step = 0; step < order->graph.step_count; step++) {
        const steporder_row *row = steporder_row_at(order, step);
        if (row->state != STEPORDER_WAITING || row->waits != 0) continue;
        steporder_open(order, step);
        steporder_spread(order);
    }
}

steporder_begun steporder_begin(steporder *order, const steporder_graph *graph, const steporder_memory *memory, const steporder_rule *rule) {
    steporder_begun begun;
    *order = (steporder){.graph = *graph, .memory = *memory, .rule = *rule};
    begun = check(order);
    if (begun.code == STEPORDER_SORTED) begun = sort(order);
    if (begun.code == STEPORDER_SORTED) {
        open_free_steps(order);
    } else {
        *order = (steporder){0};
    }
    return begun;
}
