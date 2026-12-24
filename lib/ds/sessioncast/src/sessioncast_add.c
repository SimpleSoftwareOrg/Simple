#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/sessioncast/sessioncast.h"
#include "lib/ds/sessioncast/src/sessioncast_internal.h"

static bool is_empty(const sessioncast_row *row) {
    return row->key.width == SESSIONCAST_FROM_NOTHING;
}

static bool goes_before(const sessioncast_row *row, const sessioncast_row *other) {
    if (is_empty(row) || is_empty(other)) return !is_empty(other);
    return row->used_at < other->used_at;
}

static sessioncast_row *place_for(sessioncast_row *rows, uint32_t capacity, const sessioncast_key *key) {
    sessioncast_row *place = &rows[sessioncast_slot(key, 0, capacity)];
    for (uint32_t step = 0; step < sessioncast_slots(capacity); step++) {
        sessioncast_row *row = &rows[sessioncast_slot(key, step, capacity)];
        if (sessioncast_holds(row, key)) return row;
        if (goes_before(row, place)) place = row;
    }
    return place;
}

static void keep(sessioncast_row *row, const sessioncast_figures *used) {
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        uint32_t *values = row->values[figure];
        if (used->of[figure] == DEMAND_UNKNOWN) continue;
        memmove(values + 1, values, (SESSIONCAST_RUNS - 1) * sizeof *values);
        values[0] = used->of[figure] + 1u;
    }
    if (row->stop_lasts == 0) return;
    row->stop_lasts--;
    if (row->stop_lasts == 0) memset(row->at_least, 0, sizeof row->at_least);
}

static void lift(sessioncast_row *row, const sessioncast_figures *used) {
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        uint32_t value = used->of[figure];
        if (value != DEMAND_UNKNOWN && value >= row->at_least[figure]) row->at_least[figure] = value + 1u;
    }
    row->stop_lasts = SESSIONCAST_RUNS;
}

static bool enter(sessioncast_row *row, const sessioncast_key *key, const sessioncast_end *end) {
    bool same = sessioncast_holds(row, key);
    bool pushes_out = !same && !is_empty(row);
    if (pushes_out && end->stopped) return false;
    if (!same) memset(row, 0, sizeof *row);
    row->key = *key;
    row->used_at = end->ended_at;
    if (end->stopped) {
        lift(row, &end->used);
    } else {
        keep(row, &end->used);
    }
    return pushes_out;
}

bool sessioncast_add(sessioncast_row *rows, uint32_t capacity, const sessioncast_end *end) {
    bool pushed_out = false;
    if (capacity == 0) return false;
    for (uint32_t width = SESSIONCAST_FROM_ROLE; width >= sessioncast_narrowest(&end->who); width--) {
        sessioncast_key key = sessioncast_key_of(&end->who, width);
        if (enter(place_for(rows, capacity, &key), &key, end)) pushed_out = true;
    }
    return pushed_out;
}
