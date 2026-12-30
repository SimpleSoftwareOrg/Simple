#include <stdint.h>
#include <string.h>

#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/src/relguard_internal.h"

enum { SPLIT_HALVES = 2 };

uint64_t relguard_scaled(uint64_t value, uint32_t factor) {
    uint64_t hundreds = value / RELGUARD_HUNDRED;
    if (factor != 0 && hundreds >= UINT64_MAX / factor) return UINT64_MAX;
    return hundreds * factor + value % RELGUARD_HUNDRED * factor / RELGUARD_HUNDRED;
}

static uint32_t place_of(const relguard_times *times, uint64_t time_ns) {
    uint32_t low = 0;
    uint32_t high = times->count;
    while (low < high) {
        uint32_t middle = (low + high) / SPLIT_HALVES;
        if (times->sorted[middle] < time_ns) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static void drop_oldest(relguard_times *times) {
    uint32_t place = place_of(times, times->ring[times->next]);
    times->count--;
    memmove(&times->sorted[place], &times->sorted[place + 1u], (times->count - place) * sizeof times->sorted[0]);
}

void relguard_times_add(relguard_times *times, uint32_t last, uint64_t time_ns) {
    uint32_t place;
    if (times->count == last) drop_oldest(times);
    place = place_of(times, time_ns);
    memmove(&times->sorted[place + 1u], &times->sorted[place], (times->count - place) * sizeof times->sorted[0]);
    times->sorted[place] = time_ns;
    times->count++;
    times->ring[times->next] = time_ns;
    times->next = (times->next + 1u) % last;
}

uint64_t relguard_times_middle(const relguard_times *times) {
    return times->sorted[times->count / SPLIT_HALVES];
}

uint64_t relguard_times_largest(const relguard_times *times) {
    return times->count == 0 ? 0 : times->sorted[times->count - 1u];
}
