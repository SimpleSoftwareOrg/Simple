#include <string.h>

#include "lib/view/spanrows/src/spanrows_internal.h"

enum { FILL_PARTS = 100, FILL_NOTHING = 0, FILL_LAST_STEP = 2, FILL_TAP_US = 600 * SPANROWS_MICROSECONDS_IN_SECOND };

static bool fill_is_short(const spanrows_work *work, uint32_t index) {
    return work->room->nodes[index].length * FILL_PARTS < work->whole_us;
}

static bool fill_may_join(const spanrows_work *work, uint32_t index) {
    if (work->step == FILL_NOTHING) return false;
    if (work->spans[index].result == SPANROWS_FAULT) return false;
    if (fill_is_short(work, index)) return true;
    return work->step == FILL_LAST_STEP && (work->room->nodes[index].marks & SPANROWS_SLOWEST) == 0;
}

static void fill_begin(const spanrows_work *work) {
    spanrows_node *nodes = work->room->nodes;
    memset(work->rows->rows, 0, sizeof work->rows->rows);
    work->rows->count = 0;
    work->rows->left_out = 0;
    work->rows->faults_left_out = 0;
    for (uint32_t index = 0; index <= work->count; index++) {
        nodes[index].group = SPANROWS_NOWHERE;
        nodes[index].joined = index < work->count && fill_may_join(work, index) ? 1 : 0;
    }
    for (uint32_t left = work->count; left > 0; left--) {
        const spanrows_node *node = &nodes[work->room->order[left - 1]];
        spanrows_node *cause = &nodes[node->cause];
        if (node->joined == 0) cause->joined = 0;
    }
    nodes[work->count].joined = 0;
}

static uint32_t fill_choose(const spanrows_work *work, uint32_t index) {
    const spanrows_node *node = &work->room->nodes[index];
    spanrows_node *cause = &work->room->nodes[node->cause];
    uint32_t row = SPANROWS_LEFT_OUT;
    if (node->joined != 0 && cause->joined != 0) return cause->row;
    if (node->joined != 0 && cause->group != SPANROWS_NOWHERE) return cause->group;
    if (work->rows->count < SPANROWS_ROWS_MAX) {
        row = work->rows->count;
        work->rows->count++;
    }
    if (node->joined != 0) cause->group = row;
    return row;
}

static void fill_measure(const spanrows_node *node, spanrows_row *row) {
    uint64_t end = node->start + node->length;
    uint64_t free_us = UINT64_MAX - row->sum_us;
    if (node->start < row->start) row->start = node->start;
    if (end > row->end) row->end = end;
    row->sum_us += node->length < free_us ? node->length : free_us;
}

static void fill_add(const spanrows_work *work, uint32_t index) {
    const spanrows_node *node = &work->room->nodes[index];
    const spanrows_span *span = &work->spans[index];
    spanrows_row *row = &work->rows->rows[node->row];
    if (row->spans == 0) {
        *row = (spanrows_row){.key = span->key, .start = node->start, .name = span->name, .level = node->level, .result = span->result};
    } else {
        row->marks |= SPANROWS_JOINED;
    }
    fill_measure(node, row);
    row->spans++;
    row->marks |= node->marks;
    if (!fill_is_short(work, index)) row->marks |= SPANROWS_LONG_TOO;
    if (span->result == SPANROWS_RUNNING) row->result = SPANROWS_RUNNING;
}

static void fill_step(const spanrows_work *work) {
    fill_begin(work);
    for (uint32_t place = 0; place < work->count; place++) {
        uint32_t index = work->room->order[place];
        uint32_t row = fill_choose(work, index);
        work->room->nodes[index].row = row;
        if (row != SPANROWS_LEFT_OUT) {
            fill_add(work, index);
            continue;
        }
        work->rows->left_out++;
        if (work->spans[index].result == SPANROWS_FAULT) work->rows->faults_left_out++;
    }
}

static void fill_units(const spanrows_work *work) {
    spanrows *rows = work->rows;
    bool is_tap = work->whole_us <= FILL_TAP_US;
    uint64_t zero = is_tap ? work->from_us : 0;
    uint64_t unit = is_tap ? 1 : SPANROWS_MICROSECONDS_IN_SECOND;
    rows->unit = is_tap ? SPANROWS_MICROSECONDS : SPANROWS_SECONDS;
    rows->from = (work->from_us - zero) / unit;
    rows->until = (work->from_us + work->whole_us - zero + unit - 1) / unit;
    for (uint32_t index = 0; index < rows->count; index++) {
        spanrows_row *row = &rows->rows[index];
        row->start = (row->start - zero) / unit;
        row->end = (row->end - zero) / unit;
        if ((row->marks & SPANROWS_JOINED) == 0) row->marks &= ~(uint32_t)SPANROWS_LONG_TOO;
    }
}

spanrows_answer spanrows_look(const spanrows_spans *spans, spanrows_room *room, spanrows *rows) {
    spanrows_work work = {.spans = spans->spans, .room = room, .rows = rows, .now_us = spans->now_us, .count = spans->count};
    memset(rows, 0, sizeof *rows);
    if (spans->count > SPANROWS_SPANS_MAX) return (spanrows_answer){.status = SPANROWS_TOO_MANY, .span = spans->count};
    spanrows_answer answer = spanrows_take_keys(&work);
    if (answer.status != SPANROWS_READY || work.count == 0) return answer;
    spanrows_find_causes(&work);
    spanrows_cut_rings(&work);
    spanrows_set_order(&work);
    spanrows_find_slowest(&work);
    work.from_us = room->nodes[room->order[0]].start;
    work.whole_us = room->nodes[work.count].last - work.from_us;
    fill_step(&work);
    while (rows->left_out > 0 && work.step < FILL_LAST_STEP) {
        work.step++;
        fill_step(&work);
    }
    fill_units(&work);
    return answer;
}
