#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/src/landline_internal.h"

uint32_t landline_find(const landline *line, uint32_t seat) {
    uint32_t index = 0;
    while (index < line->count && line->changes[index].seat != seat) index++;
    return index;
}

static bool goes_before(const landline_change *change, const landline_change *other) {
    if (change->repair != other->repair) return change->repair != 0;
    return change->place < other->place;
}

void landline_put(landline *line, const landline_change *change) {
    uint32_t index = line->count;
    for (; index > 0 && goes_before(change, &line->changes[index - 1u]); index--) line->changes[index] = line->changes[index - 1u];
    line->changes[index] = *change;
    line->count++;
}

void landline_take(landline *line, uint32_t first, uint32_t count) {
    landline_change *changes = line->changes;
    uint32_t left = line->count - count;
    memmove(&changes[first], &changes[first + count], (left - first) * sizeof changes[0]);
    line->count = left;
}
