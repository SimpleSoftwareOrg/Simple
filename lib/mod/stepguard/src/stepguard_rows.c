#include <stdint.h>

#include "lib/mod/stepguard/src/stepguard_glue.h"

uint32_t stepguard_sum(uint32_t first, uint32_t second) {
    return second > UINT32_MAX - first ? UINT32_MAX : first + second;
}

void stepguard_slot_add(stepguard_slot *slot, const stepguard_slot *more) {
    slot->count = stepguard_sum(slot->count, more->count);
    for (uint32_t row = 0; row < STEPGUARD_KINDS; row++) slot->by_row[row] = stepguard_sum(slot->by_row[row], more->by_row[row]);
}

static void row_give(stepguard_counts *counts, uint32_t row, uint16_t kind) {
    uint32_t total = counts->rows[row].total;
    counts->rows[row] = (stepguard_row){.total = total, .borrowed = total, .kind = kind};
    counts->fresh.by_row[row] = 0;
    for (uint32_t index = 0; index < STEPGUARD_SLOTS; index++) counts->slots[index].by_row[row] = 0;
}

static uint32_t row_for(stepguard_counts *counts, uint16_t kind) {
    const stepguard_row *rows = counts->rows;
    uint32_t least = 0;
    for (uint32_t index = 0; index < STEPGUARD_KINDS; index++) {
        if (rows[index].total != 0 && rows[index].kind == kind) return index;
        if (rows[index].total < rows[least].total) least = index;
    }
    row_give(counts, least, kind);
    return least;
}

void stepguard_row_note(stepguard_counts *counts, const ev_step_refused *event) {
    uint32_t index = row_for(counts, event->kind);
    stepguard_row *row = &counts->rows[index];
    counts->fresh.by_row[index] = stepguard_sum(counts->fresh.by_row[index], 1);
    row->total = stepguard_sum(row->total, 1);
    row->reason = event->reason;
    row->module = event->module;
    row->emit_kind = event->emit_kind;
}

const stepguard_row *stepguard_row_worst(const stepguard_row *rows, const stepguard_slot *window) {
    uint32_t worst = 0;
    for (uint32_t index = 1; index < STEPGUARD_KINDS; index++) {
        if (window->by_row[index] > window->by_row[worst]) worst = index;
    }
    return &rows[worst];
}
