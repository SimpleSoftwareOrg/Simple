#include <stdint.h>

#include "lib/ds/wholeask/src/wholeask_internal.h"
#include "lib/ds/wholeask/wholeask.h"

enum { KINDS = 8, SPAN_MS = WHOLEASK_TIME_MOST_MS + 1, MEDIAN_HALVES = 2 };

static uint64_t middle_of(const wholeask_case *given, uint32_t modes, uint64_t *known) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < given->count; index++) {
        const wholeask_time *time = &given->times[index];
        if (time->expected_ms == 0 || (modes != 0 && time->modes != modes)) continue;
        known[count] = time->expected_ms;
        count++;
    }
    wholeask_sort(known, count);
    return count != 0 ? known[(count - 1u) / MEDIAN_HALVES] : 0;
}

static uint64_t time_of(const wholeask_time *time, const uint64_t *middles) {
    uint64_t middle = middles[time->modes] != 0 ? middles[time->modes] : middles[0];
    if (time->expected_ms != 0) return time->expected_ms;
    return middle != 0 ? middle : 1u;
}

void wholeask_fill(const wholeask_case *given, wholeask_room *room) {
    uint64_t middles[KINDS];
    for (uint32_t modes = 0; modes < KINDS; modes++) middles[modes] = middle_of(given, modes, room->keys);
    for (uint32_t index = 0; index < given->count; index++) {
        uint64_t length_ms = time_of(&given->times[index], middles);
        uint64_t rank = (uint64_t)given->times[index].modes * SPAN_MS + (WHOLEASK_TIME_MOST_MS - length_ms);
        room->times_ms[index] = length_ms;
        room->keys[index] = rank * WHOLEASK_TARGETS + index;
    }
    wholeask_sort(room->keys, given->count);
}

static uint32_t shortest_of(const uint64_t *lengths_ms, uint32_t parts) {
    uint32_t shortest = 0;
    for (uint32_t part = 1; part < parts; part++) {
        if (lengths_ms[part] < lengths_ms[shortest]) shortest = part;
    }
    return shortest;
}

static uint64_t longest_of(const uint64_t *lengths_ms) {
    uint64_t longest_ms = 0;
    for (uint32_t part = 0; part < BUILDASK_PARTS; part++) {
        if (lengths_ms[part] > longest_ms) longest_ms = lengths_ms[part];
    }
    return longest_ms;
}

void wholeask_deal(const wholeask_case *given, uint32_t parts, wholeask_room *room, uint64_t *longest_ms) {
    uint64_t lengths_ms[BUILDASK_PARTS] = {0};
    for (uint32_t rank = 0; rank < given->count; rank++) {
        uint64_t index = room->keys[rank] % WHOLEASK_TARGETS;
        uint32_t part = shortest_of(lengths_ms, parts);
        room->part_of[index] = part;
        lengths_ms[part] += room->times_ms[index];
    }
    if (longest_ms != NULL) *longest_ms = longest_of(lengths_ms);
}
