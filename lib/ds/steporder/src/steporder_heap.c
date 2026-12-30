#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/steporder/src/steporder_internal.h"
#include "lib/ds/steporder/steporder.h"

enum { HEAP_ARITY = 2 };

static bool goes_first(const steporder *order, uint32_t step, uint32_t other) {
    const steporder_row *left = steporder_row_at(order, step);
    const steporder_row *right = steporder_row_at(order, other);
    if (left->first != right->first) return left->first;
    if (left->chain_ms != right->chain_ms) return left->chain_ms > right->chain_ms;
    return step < other;
}

static void rise(steporder *order, uint32_t place) {
    uint32_t *heap = order->memory.heap;
    uint32_t step = heap[place];
    while (place != 0 && goes_first(order, step, heap[(place - 1u) / HEAP_ARITY])) {
        heap[place] = heap[(place - 1u) / HEAP_ARITY];
        place = (place - 1u) / HEAP_ARITY;
    }
    heap[place] = step;
}

static uint32_t first_child(const steporder *order, uint32_t place) {
    const uint32_t *heap = order->memory.heap;
    uint32_t child = HEAP_ARITY * place + 1u;
    if (child + 1u < order->ready && goes_first(order, heap[child + 1u], heap[child])) return child + 1u;
    return child;
}

static void sink(steporder *order, uint32_t place) {
    uint32_t *heap = order->memory.heap;
    uint32_t step = heap[place];
    uint32_t child = first_child(order, place);
    while (child < order->ready && goes_first(order, heap[child], step)) {
        heap[place] = heap[child];
        place = child;
        child = first_child(order, place);
    }
    heap[place] = step;
}

void steporder_push(steporder *order, uint32_t step) {
    uint32_t place = order->ready++;
    order->memory.heap[place] = step;
    rise(order, place);
}

uint32_t steporder_pop(steporder *order) {
    uint32_t *heap = order->memory.heap;
    uint32_t step = heap[0];
    order->ready--;
    heap[0] = heap[order->ready];
    sink(order, 0);
    return step;
}
