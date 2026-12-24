#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/src/landline_internal.h"

uint32_t landline_waiting(const landline *line) {
    return line->count - line->held;
}

uint32_t landline_find(const landline *line, uint32_t seat) {
    uint32_t index = 0;
    while (index < line->count && line->changes[index].seat != seat) index++;
    return index;
}

static bool goes_before(const landline_change *change, const landline_change *other) {
    if (change->repair != other->repair) return change->repair > other->repair;
    return change->place < other->place;
}

void landline_put(landline *line, const landline_change *change, uint32_t first, uint32_t end) {
    landline_change *changes = line->changes;
    uint32_t index = end;
    memmove(&changes[end + 1u], &changes[end], (line->count - end) * sizeof changes[0]);
    for (; index > first && goes_before(change, &changes[index - 1u]); index--) changes[index] = changes[index - 1u];
    changes[index] = *change;
    line->count++;
}

void landline_take(landline *line, uint32_t first, uint32_t count) {
    landline_change *changes = line->changes;
    uint32_t left = line->count - count;
    memmove(&changes[first], &changes[first + count], (left - first) * sizeof changes[0]);
    line->count = left;
}

landline_rc landline_hold(landline *line, const landline_fact *fact) {
    uint32_t index = landline_find(line, fact->seat);
    landline_change change;
    if (line->landing != 0) return LANDLINE_LANDING_OPEN;
    if (index == line->count) return LANDLINE_NO_SUCH_SEAT;
    if (index >= landline_waiting(line)) return LANDLINE_HELD_ALREADY;
    if (landline_find(line, fact->other_seat) >= index) return LANDLINE_NOT_AHEAD;
    change = line->changes[index];
    change.blocker = fact->other_seat;
    landline_take(line, index, 1);
    landline_put(line, &change, landline_waiting(line), line->count);
    line->held++;
    return LANDLINE_APPLIED;
}

void landline_free_held(landline *line) {
    for (uint32_t index = landline_waiting(line); index < line->count; index++) {
        landline_change change = line->changes[index];
        if (landline_find(line, change.blocker) != line->count) continue;
        landline_take(line, index, 1);
        line->held--;
        line->newest_place++;
        change.place = line->newest_place;
        landline_put(line, &change, 0, landline_waiting(line));
    }
}
