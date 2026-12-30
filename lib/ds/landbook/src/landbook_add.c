#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/ds/landbook/landbook.h"
#include "lib/ds/landbook/src/landbook_internal.h"

_Static_assert(LANDBOOK_MACHINES <= UINT8_MAX + 1u, "a machine index fits into a byte");

enum { HASH_SHIFT = 32 };

static const uint64_t golden_ratio = 0x9E3779B97F4A7C15u;
static const uint64_t check_factor = 0xBF58476D1CE4E5B9u;

bool landbook_is_empty(const landbook_row *row) {
    return row->reds == 0 && row->green_machines == 0;
}

bool landbook_belongs(const landbook_row *row, const landbook_key *key) {
    return !landbook_is_empty(row) && row->tree == key->tree && row->check == key->check;
}

uint32_t landbook_slots(uint32_t capacity) {
    return capacity < LANDBOOK_SLOTS ? capacity : LANDBOOK_SLOTS;
}

uint32_t landbook_slot(const landbook_key *key, uint32_t step, uint32_t capacity) {
    uint64_t hash = ((key->tree ^ (key->check * check_factor)) * golden_ratio) >> HASH_SHIFT;
    return (hash + step) % capacity;
}

static bool goes_before(const landbook_row *row, const landbook_row *other) {
    if (landbook_is_empty(row) || landbook_is_empty(other)) return !landbook_is_empty(other);
    return row->newest < other->newest;
}

static landbook_row *place_for(landbook_row *rows, uint32_t capacity, const landbook_key *key) {
    landbook_row *place = &rows[landbook_slot(key, 0, capacity)];
    for (uint32_t step = 0; step < landbook_slots(capacity); step++) {
        landbook_row *row = &rows[landbook_slot(key, step, capacity)];
        if (landbook_belongs(row, key)) return row;
        if (goes_before(row, place)) place = row;
    }
    return place;
}

static bool knows(const landbook_row *row, const landbook_run *run) {
    for (uint32_t index = 0; index < row->reds; index++) {
        if (row->red_runs[index] == run->number) return true;
    }
    if (run->number == row->newest) return true;
    return run->said == LANDBOOK_GREEN && run->number < row->newest && (row->green_machines >> run->machine & 1u) != 0;
}

static void enter(landbook_row *row, const landbook_run *run) {
    if (run->number > row->newest) row->newest = run->number;
    if (run->said == LANDBOOK_GREEN) {
        row->green_machines |= UINT32_C(1) << run->machine;
        return;
    }
    row->red_runs[row->reds] = run->number;
    row->red_machines[row->reds] = core_at_most_u8(run->machine, LANDBOOK_MACHINES - 1u);
    row->reds++;
}

landbook_rc landbook_add(landbook_row *rows, uint32_t capacity, const landbook_run *run) {
    landbook_row *row;
    landbook_rc rc = LANDBOOK_ADDED;
    if (run->said != LANDBOOK_RED && run->said != LANDBOOK_GREEN) return LANDBOOK_SEEN;
    if (capacity == 0 || run->machine >= LANDBOOK_MACHINES) return LANDBOOK_FULL;
    row = place_for(rows, capacity, &run->key);
    if (landbook_belongs(row, &run->key)) {
        if (knows(row, run)) return LANDBOOK_SEEN;
        if (run->said == LANDBOOK_RED && row->reds == LANDBOOK_REDS) return LANDBOOK_FULL;
    } else {
        if (!landbook_is_empty(row)) rc = LANDBOOK_PUSHED_OUT;
        *row = (landbook_row){.tree = run->key.tree, .check = run->key.check};
    }
    enter(row, run);
    return rc;
}
