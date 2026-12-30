#include <stddef.h>
#include <stdint.h>

#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/src/checkfigures_internal.h"

enum { SEARCH_HALVES = 2 };

enum { HASH_SHIFT = 32 };

static const uint64_t golden_ratio = 0x9E3779B97F4A7C15u;
static const uint64_t corner_factor = 0xC2B2AE3D27D4EB4Fu;

static uint32_t usable(uint32_t capacity) {
    return capacity < CHECKFIGURES_ROWS_MOST ? capacity : CHECKFIGURES_ROWS_MOST;
}

static uint32_t bucket_of(uint32_t capacity, uint64_t check, uint32_t corner) {
    uint64_t hash = ((check + corner * corner_factor) * golden_ratio) >> HASH_SHIFT;
    return hash % usable(capacity);
}

uint32_t checkfigures_slot(const checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner) {
    uint32_t link = capacity == 0 ? 0 : rows[bucket_of(capacity, check, corner)].first_link;
    for (; link != 0; link = rows[link - 1u].next_link) {
        if (rows[link - 1u].check == check && rows[link - 1u].corner == corner) return link - 1u;
    }
    return CHECKFIGURES_NONE;
}

uint32_t checkfigures_slot_or_new(checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner) {
    uint32_t slot = checkfigures_slot(rows, capacity, check, corner);
    uint32_t count = checkfigures_count(rows, capacity);
    uint32_t bucket;
    if (slot != CHECKFIGURES_NONE) return slot;
    if (count == usable(capacity)) return CHECKFIGURES_NONE;
    bucket = bucket_of(capacity, check, corner);
    rows[count].check = check;
    rows[count].corner = corner;
    rows[count].next_link = rows[bucket].first_link;
    rows[bucket].first_link = count + 1u;
    return count;
}

static uint32_t *link_to(checkfigures_row *rows, uint32_t capacity, uint32_t slot) {
    uint32_t *link = &rows[bucket_of(capacity, rows[slot].check, rows[slot].corner)].first_link;
    while (*link != slot + 1u) link = &rows[*link - 1u].next_link;
    return link;
}

static void place(checkfigures_row *rows, uint32_t slot, checkfigures_row row) {
    row.first_link = rows[slot].first_link;
    rows[slot] = row;
}

static void take_out(checkfigures_row *rows, uint32_t capacity, uint32_t slot, uint32_t last) {
    *link_to(rows, capacity, slot) = rows[slot].next_link;
    if (slot != last) {
        *link_to(rows, capacity, last) = slot + 1u;
        place(rows, slot, rows[last]);
    }
    place(rows, last, (checkfigures_row){0});
}

checkfigures_rc checkfigures_leave(checkfigures_row *rows, uint32_t capacity, uint64_t check) {
    uint32_t count = checkfigures_count(rows, capacity);
    uint32_t left = count;
    for (uint32_t slot = count; slot != 0; slot--) {
        if (rows[slot - 1u].check != check) continue;
        left--;
        take_out(rows, capacity, slot - 1u, left);
    }
    return left == count ? CHECKFIGURES_NO_SUCH_ROW : CHECKFIGURES_APPLIED;
}

uint32_t checkfigures_count(const checkfigures_row *rows, uint32_t capacity) {
    uint32_t low = 0;
    uint32_t high = usable(capacity);
    while (low < high) {
        uint32_t middle = (low + high) / SEARCH_HALVES;
        if (rows[middle].check != 0) low = middle + 1u;
        else high = middle;
    }
    return low;
}

const checkfigures_row *checkfigures_find(const checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner) {
    uint32_t slot = checkfigures_slot(rows, capacity, check, corner);
    return slot == CHECKFIGURES_NONE ? NULL : &rows[slot];
}
