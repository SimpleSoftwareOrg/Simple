#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/costbook/costbook.h"
#include "lib/ds/costbook/src/costbook_internal.h"

enum { WHOLE_SPEED = 1000 };

static uint32_t at_reference(uint32_t time_ms, uint32_t speed_milli) {
    uint64_t scaled = ((uint64_t)time_ms * speed_milli + WHOLE_SPEED - 1u) / WHOLE_SPEED;
    if (time_ms == DEMAND_UNKNOWN || speed_milli == 0) return DEMAND_UNKNOWN;
    if (scaled > DEMAND_LARGEST) return DEMAND_LARGEST;
    return scaled & UINT32_MAX;
}

static void keep(uint32_t *values, uint32_t value) {
    if (value == DEMAND_UNKNOWN) return;
    memmove(values + 1, values, (COSTBOOK_VALUES - 1) * sizeof *values);
    values[0] = value + 1u;
}

static bool goes_before(const costbook_row *row, const costbook_row *other) {
    if (row->type == COSTBOOK_EMPTY_ROW || other->type == COSTBOOK_EMPTY_ROW) return other->type != COSTBOOK_EMPTY_ROW;
    return row->used_at < other->used_at;
}

static costbook_row *place_for(costbook_row *rows, uint32_t capacity, costbook_key key) {
    costbook_row *place = &rows[costbook_slot(key, 0, capacity)];
    for (uint32_t step = 0; step < costbook_slots(capacity); step++) {
        costbook_row *row = &rows[costbook_slot(key, step, capacity)];
        if (row->type == key.type && row->key == key.number) return row;
        if (goes_before(row, place)) place = row;
    }
    return place;
}

static bool enter(costbook_row *row, costbook_key key, const costbook_end *end) {
    costbook_figures used = costbook_figures_of(&end->used);
    bool same = row->type == key.type && row->key == key.number;
    bool pushed_out = !same && row->type != COSTBOOK_EMPTY_ROW;
    if (!same) memset(row, 0, sizeof *row);
    used.of[COSTBOOK_RUN] = at_reference(used.of[COSTBOOK_RUN], end->speed_milli);
    used.of[COSTBOOK_PROCESSOR] = at_reference(used.of[COSTBOOK_PROCESSOR], end->speed_milli);
    row->key = key.number;
    row->type = key.type;
    row->used_at = end->ended_at;
    for (uint32_t figure = 0; figure < COSTBOOK_FIGURES; figure++) keep(row->values[figure], used.of[figure]);
    return pushed_out;
}

bool costbook_add(costbook_row *rows, uint32_t capacity, const costbook_end *end) {
    costbook_key kind = {end->kind, COSTBOOK_KIND_ROW};
    costbook_key job_class = {end->job_class, COSTBOOK_CLASS_ROW};
    bool pushed_out;
    if (capacity == 0 || end->stop != COSTBOOK_NOT_STOPPED) return false;
    pushed_out = enter(place_for(rows, capacity, job_class), job_class, end);
    if (end->kind == 0) return pushed_out;
    return enter(place_for(rows, capacity, kind), kind, end) || pushed_out;
}
