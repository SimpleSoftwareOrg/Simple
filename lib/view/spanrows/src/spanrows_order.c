#include <string.h>

#include "lib/view/spanrows/src/spanrows_internal.h"

enum { MERGE_FACTOR = 2 };

static uint32_t order_least(uint32_t number, uint32_t most) {
    return number < most ? number : most;
}

static void order_merge(const spanrows_work *work, uint32_t low, uint32_t width) {
    const spanrows_node *nodes = work->room->nodes;
    const uint32_t *order = work->room->order;
    uint32_t middle = order_least(low + width, work->count);
    uint32_t high = order_least(middle + width, work->count);
    uint32_t left = low;
    uint32_t right = middle;
    for (uint32_t place = low; place < high; place++) {
        bool is_right = left == middle || (right < high && nodes[order[right]].start < nodes[order[left]].start);
        uint32_t *side = is_right ? &right : &left;
        work->room->spare[place] = order[*side];
        *side += 1;
    }
}

static void order_sort(const spanrows_work *work) {
    uint32_t *order = work->room->order;
    for (uint32_t index = 0; index < work->count; index++) order[index] = index;
    for (uint32_t width = 1; width < work->count; width *= MERGE_FACTOR) {
        for (uint32_t low = 0; low < work->count; low += MERGE_FACTOR * width) order_merge(work, low, width);
        memcpy(order, work->room->spare, work->count * sizeof *order);
    }
}

static uint32_t order_step(const spanrows_node *nodes, uint32_t root, uint32_t here) {
    if (nodes[here].first != SPANROWS_NOWHERE) return nodes[here].first;
    while (here != root && nodes[here].next == SPANROWS_NOWHERE) here = nodes[here].cause;
    return here == root ? SPANROWS_NOWHERE : nodes[here].next;
}

static void order_hang(spanrows_node *nodes, uint32_t root, uint32_t index) {
    spanrows_node *node = &nodes[index];
    const spanrows_node *cause = &nodes[node->cause];
    if (node->cause == root) return;
    node->level = cause->level + 1;
    if (node->start < cause->start) {
        node->start = cause->start;
        node->marks |= SPANROWS_MOVED;
    }
}

void spanrows_set_order(const spanrows_work *work) {
    spanrows_node *nodes = work->room->nodes;
    uint32_t *order = work->room->order;
    uint32_t place = 0;
    order_sort(work);
    for (uint32_t left = work->count; left > 0; left--) {
        uint32_t index = order[left - 1];
        nodes[index].next = nodes[nodes[index].cause].first;
        nodes[nodes[index].cause].first = index;
    }
    for (uint32_t here = nodes[work->count].first; here != SPANROWS_NOWHERE; here = order_step(nodes, work->count, here)) {
        order_hang(nodes, work->count, here);
        order[place] = here;
        place++;
    }
}

static uint64_t order_time(const spanrows_node *node) {
    return node->last - node->start;
}

static void order_follow(spanrows_node *nodes, uint32_t index) {
    spanrows_node *node = &nodes[index];
    spanrows_node *cause = &nodes[node->cause];
    uint64_t end = node->start + node->length;
    if (node->last < end) node->last = end;
    if (cause->last < node->last) cause->last = node->last;
    if (cause->slowest == SPANROWS_NOWHERE || order_time(node) >= order_time(&nodes[cause->slowest])) cause->slowest = index;
}

void spanrows_find_slowest(const spanrows_work *work) {
    spanrows_node *nodes = work->room->nodes;
    for (uint32_t left = work->count; left > 0; left--) order_follow(nodes, work->room->order[left - 1]);
    for (uint32_t here = nodes[work->count].slowest; here != SPANROWS_NOWHERE; here = nodes[here].slowest) nodes[here].marks |= SPANROWS_SLOWEST;
}
