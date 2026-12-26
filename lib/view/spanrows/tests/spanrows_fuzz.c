#include <stdlib.h>
#include <string.h>

#include "lib/view/spanrows/tests/spanrows_kit.h"

enum { FUZZ_HEAD = 2, FUZZ_PIECE = 6, FUZZ_SPANS = 700, FUZZ_FEW = 40, FUZZ_RAW = 64, FUZZ_BYTE = 256, FUZZ_TICK = 64, FUZZ_RESULTS = 3 };

typedef struct fuzz_span {
    const spanrows_row *row;
    uint64_t start;
    uint64_t length;
    uint64_t last;
    uint32_t cause;
    uint32_t level;
    bool on_ring;
    uint8_t reserved[7];
} fuzz_span;

static const spanrows_span *fuzz_spans;
static fuzz_span fuzz_model[FUZZ_FEW];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint64_t fuzz_pair(const uint8_t *data) {
    return data[0] + (uint64_t)data[1] * FUZZ_BYTE;
}

static uint32_t fuzz_fill(const uint8_t *data, size_t size) {
    static const spanrows_result results[FUZZ_RESULTS] = {SPANROWS_RUNNING, SPANROWS_GOOD, SPANROWS_FAULT};
    uint32_t count = 0;
    spanrows_kit_clear();
    while (count < FUZZ_SPANS && (count + 1) * (size_t)FUZZ_PIECE <= size) count++;
    for (uint32_t index = 0; index < count; index++) {
        const uint8_t *piece = data + index * (size_t)FUZZ_PIECE;
        uint64_t start = piece[2] * (uint64_t)FUZZ_TICK;
        spanrows_span *span = spanrows_kit_add(index + 1, fuzz_pair(piece) % (count + 2), start, start + fuzz_pair(piece + 3));
        span->result = results[piece[5] % FUZZ_RESULTS];
        if (index == 0) fuzz_spans = span;
    }
    return count;
}

static uint64_t fuzz_length(const spanrows_span *span, uint64_t now_us) {
    if (span->result != SPANROWS_RUNNING) return span->end_us - span->start_us;
    return now_us > span->start_us ? now_us - span->start_us : 0;
}

static uint32_t fuzz_check_row(uint32_t index, uint32_t levels) {
    const spanrows_row *row = &spanrows_kit_rows.rows[index];
    bool joined = (row->marks & SPANROWS_JOINED) != 0;
    fuzz_require(row->level <= levels && row->start <= row->end);
    fuzz_require(row->start >= spanrows_kit_rows.from && row->end <= spanrows_kit_rows.until);
    fuzz_require(joined == (row->spans > 1) && !(joined && row->result == SPANROWS_FAULT));
    fuzz_require(joined || (row->marks & SPANROWS_LONG_TOO) == 0);
    return row->level + 1;
}

static void fuzz_check(uint32_t count, uint64_t now_us) {
    uint64_t sum = 0;
    uint32_t spans = spanrows_kit_rows.left_out;
    uint32_t faults = spanrows_kit_rows.faults_left_out;
    uint32_t levels = 0;
    fuzz_require(spanrows_kit_rows.count <= SPANROWS_ROWS_MAX);
    fuzz_require(count > SPANROWS_ROWS_MAX || spanrows_kit_rows.count == count);
    for (uint32_t index = 0; index < spanrows_kit_rows.count; index++) {
        const spanrows_row *row = &spanrows_kit_rows.rows[index];
        levels = fuzz_check_row(index, levels);
        spans += row->spans;
        sum += row->sum_us;
        faults += row->result == SPANROWS_FAULT ? 1u : 0u;
    }
    for (uint32_t index = 0; index < count; index++) {
        sum -= fuzz_length(&fuzz_spans[index], now_us);
        faults -= fuzz_spans[index].result == SPANROWS_FAULT ? 1u : 0u;
    }
    fuzz_require(spans == count && faults == 0 && (sum == 0 || spanrows_kit_rows.left_out > 0));
}

static uint32_t fuzz_cause(uint32_t index, uint32_t count) {
    uint64_t cause = fuzz_spans[index].cause;
    return cause >= 1 && cause <= count ? (uint32_t)cause - 1 : count;
}

static bool fuzz_is_head(uint32_t index, uint32_t count) {
    uint32_t here = fuzz_cause(index, count);
    bool first = true;
    for (uint32_t step = 0; step < count && here != count && here != index; step++) {
        uint64_t start = fuzz_spans[here].start_us;
        if (start < fuzz_spans[index].start_us || (start == fuzz_spans[index].start_us && here < index)) first = false;
        here = fuzz_cause(here, count);
    }
    return here == index && first;
}

static void fuzz_model_span(uint32_t index, uint32_t count) {
    fuzz_span *span = &fuzz_model[index];
    uint32_t steps = 0;
    span->start = fuzz_spans[index].start_us;
    for (uint32_t here = span->cause; here != count; here = fuzz_model[here].cause) {
        fuzz_require(steps < count);
        if (fuzz_spans[here].start_us > span->start) span->start = fuzz_spans[here].start_us;
        steps++;
    }
    span->level = steps;
}

static void fuzz_model_ends(uint32_t count, uint64_t now_us) {
    for (uint32_t index = 0; index < count; index++) {
        fuzz_model[index].length = fuzz_length(&fuzz_spans[index], now_us);
        uint64_t end = fuzz_model[index].start + fuzz_model[index].length;
        for (uint32_t here = index; here != count; here = fuzz_model[here].cause) {
            if (fuzz_model[here].last < end) fuzz_model[here].last = end;
        }
    }
}

static uint32_t fuzz_marks(uint32_t index, uint32_t count) {
    const fuzz_span *span = &fuzz_model[index];
    uint32_t marks = span->on_ring ? SPANROWS_RING : 0u;
    if (fuzz_spans[index].cause > count) marks |= SPANROWS_CAUSE_NOT_KNOWN;
    if (span->start > fuzz_spans[index].start_us) marks |= SPANROWS_MOVED;
    for (uint32_t here = index; here != count; here = fuzz_model[here].cause) {
        const fuzz_span *one = &fuzz_model[here];
        for (uint32_t other = 0; other < count; other++) {
            const fuzz_span *two = &fuzz_model[other];
            uint64_t time = two->last - two->start;
            if (two->cause != one->cause || time < one->last - one->start) continue;
            if (time > one->last - one->start || two->row < one->row) return marks;
        }
    }
    return marks | SPANROWS_SLOWEST;
}

static void fuzz_check_place(uint32_t index, uint32_t count) {
    const fuzz_span *span = &fuzz_model[index];
    const spanrows_row *above = span->row;
    while (above > spanrows_kit_rows.rows && above->level >= span->level) above--;
    fuzz_require(span->cause == count ? span->level == 0 : above == fuzz_model[span->cause].row);
    for (uint32_t other = 0; other < count; other++) {
        uint64_t start = fuzz_spans[other].start_us;
        if (fuzz_model[other].cause != span->cause || other == index) continue;
        bool before = start < fuzz_spans[index].start_us || (start == fuzz_spans[index].start_us && other < index);
        fuzz_require(before == (fuzz_model[other].row < span->row));
    }
}

static void fuzz_compare(uint32_t count, uint64_t now_us) {
    uint64_t from = UINT64_MAX;
    memset(fuzz_model, 0, sizeof fuzz_model);
    for (uint32_t index = 0; index < count; index++) {
        const spanrows_row *row = &spanrows_kit_rows.rows[index];
        fuzz_require(row->key >= 1 && row->key <= count && fuzz_model[row->key - 1].row == NULL);
        fuzz_model[row->key - 1].row = row;
        fuzz_model[index].on_ring = fuzz_is_head(index, count);
        fuzz_model[index].cause = fuzz_model[index].on_ring ? count : fuzz_cause(index, count);
    }
    for (uint32_t index = 0; index < count; index++) {
        fuzz_model_span(index, count);
        if (fuzz_model[index].start < from) from = fuzz_model[index].start;
    }
    fuzz_model_ends(count, now_us);
    for (uint32_t index = 0; index < count; index++) {
        const fuzz_span *span = &fuzz_model[index];
        fuzz_require(span->row->level == span->level && span->row->marks == fuzz_marks(index, count));
        fuzz_require(span->row->start == span->start - from && span->row->end == span->row->start + span->length);
        fuzz_check_place(index, count);
    }
}

static void fuzz_try_raw(const uint8_t *data, size_t size) {
    static spanrows_span raw[FUZZ_RAW];
    static const spanrows nothing;
    spanrows_spans spans = {.spans = raw};
    while (spans.count < FUZZ_RAW && (spans.count + 1) * sizeof raw[0] <= size) spans.count++;
    if (spans.count == 0) return;
    memcpy(raw, data, spans.count * sizeof raw[0]);
    memcpy(&spans.now_us, data, sizeof spans.now_us);
    spanrows_answer answer = spanrows_look(&spans, &spanrows_kit_room, &spanrows_kit_rows);
    fuzz_require(answer.status == SPANROWS_READY || memcmp(&spanrows_kit_rows, &nothing, sizeof nothing) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD + FUZZ_PIECE) return 0;
    uint64_t now_us = fuzz_pair(data);
    uint32_t count = fuzz_fill(data + FUZZ_HEAD, size - FUZZ_HEAD);
    fuzz_require(spanrows_kit_look(now_us).status == SPANROWS_READY);
    fuzz_check(count, now_us);
    if (count <= FUZZ_FEW) fuzz_compare(count, now_us);
    fuzz_try_raw(data, size);
    return 0;
}
