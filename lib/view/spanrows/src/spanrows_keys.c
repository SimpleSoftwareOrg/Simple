#include <string.h>

#include "lib/view/spanrows/src/spanrows_internal.h"

enum { KEYS_SHIFT = 50 };

static const uint64_t keys_factor = 0x9E3779B97F4A7C15u;
static const uint64_t keys_last_time = 9007199254740991u;

static uint64_t keys_slot(const spanrows_work *work, uint64_t key) {
    const uint32_t *slots = work->room->slots;
    uint64_t slot = (key * keys_factor) >> KEYS_SHIFT;
    while (slots[slot] != 0 && work->spans[slots[slot] - 1].key != key) slot = (slot + 1) % SPANROWS_SLOTS;
    return slot;
}

static spanrows_rc keys_check(const spanrows_span *span) {
    uint64_t end_us = span->result == SPANROWS_RUNNING ? span->start_us : span->end_us;
    if (span->key == 0) return SPANROWS_NO_KEY;
    if (span->result > SPANROWS_FAULT) return SPANROWS_BAD_RESULT;
    if (end_us > keys_last_time) return SPANROWS_BAD_TIME;
    return end_us < span->start_us ? SPANROWS_BACKWARDS : SPANROWS_READY;
}

spanrows_answer spanrows_take_keys(const spanrows_work *work) {
    uint32_t *slots = work->room->slots;
    memset(slots, 0, sizeof work->room->slots);
    for (uint32_t index = 0; index < work->count; index++) {
        spanrows_rc status = keys_check(&work->spans[index]);
        if (status != SPANROWS_READY) return (spanrows_answer){.status = status, .span = index};
        uint64_t slot = keys_slot(work, work->spans[index].key);
        if (slots[slot] != 0) return (spanrows_answer){.status = SPANROWS_KEY_TWICE, .span = index};
        slots[slot] = index + 1;
    }
    if (work->now_us > keys_last_time) return (spanrows_answer){.status = SPANROWS_BAD_TIME, .span = work->count};
    return (spanrows_answer){.status = SPANROWS_READY};
}

static spanrows_node keys_node(void) {
    return (spanrows_node){.first = SPANROWS_NOWHERE, .next = SPANROWS_NOWHERE, .slowest = SPANROWS_NOWHERE};
}

static uint64_t keys_length(const spanrows_span *span, uint64_t now_us) {
    if (span->result != SPANROWS_RUNNING) return span->end_us - span->start_us;
    return now_us > span->start_us ? now_us - span->start_us : 0;
}

void spanrows_find_causes(const spanrows_work *work) {
    spanrows_node *nodes = work->room->nodes;
    for (uint32_t index = 0; index < work->count; index++) {
        const spanrows_span *span = &work->spans[index];
        uint32_t found = work->room->slots[keys_slot(work, span->cause)];
        nodes[index] = keys_node();
        nodes[index].start = span->start_us;
        nodes[index].length = keys_length(span, work->now_us);
        nodes[index].cause = found != 0 ? found - 1 : work->count;
        if (found == 0 && span->cause != 0) nodes[index].marks = SPANROWS_CAUSE_NOT_KNOWN;
    }
    nodes[work->count] = keys_node();
    nodes[work->count].cause = work->count;
}

static uint32_t keys_ring_head(const spanrows_node *nodes, uint32_t entry) {
    uint32_t head = entry;
    for (uint32_t here = nodes[entry].cause; here != entry; here = nodes[here].cause) {
        bool earlier = nodes[here].start < nodes[head].start || (nodes[here].start == nodes[head].start && here < head);
        if (earlier) head = here;
    }
    return head;
}

void spanrows_cut_rings(const spanrows_work *work) {
    spanrows_node *nodes = work->room->nodes;
    for (uint32_t index = 0; index < work->count; index++) {
        uint32_t here = index;
        while (here != work->count && nodes[here].walked == 0) {
            nodes[here].walked = index + 1;
            here = nodes[here].cause;
        }
        if (here == work->count || nodes[here].walked != index + 1) continue;
        here = keys_ring_head(nodes, here);
        nodes[here].cause = work->count;
        nodes[here].marks |= SPANROWS_RING;
        work->rows->rings++;
    }
}
