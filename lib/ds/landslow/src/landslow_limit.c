#include "lib/ds/landslow/landslow.h"

#include <stdint.h>

enum { MEDIAN_HALVES = 2 };

static uint32_t middle_of(const landslow_times *times) {
    uint32_t sorted[LANDSLOW_TIMES] = {0};
    for (uint32_t index = 0; index < times->count; index++) {
        uint32_t place = index;
        while (place > 0 && sorted[place - 1u] > times->seconds[index]) {
            sorted[place] = sorted[place - 1u];
            place--;
        }
        sorted[place] = times->seconds[index];
    }
    return sorted[times->count / MEDIAN_HALVES];
}

void landslow_add(landslow_times *times, uint32_t took_s) {
    times->seconds[times->next] = took_s;
    times->next = (times->next + 1u) % LANDSLOW_TIMES;
    if (times->count < LANDSLOW_TIMES) times->count++;
}

uint32_t landslow_limit(const landslow_times *times) {
    uint32_t middle;
    if (times->count < LANDSLOW_FEWEST_TIMES) return LANDSLOW_MOST_S;
    middle = middle_of(times);
    if (middle >= LANDSLOW_MOST_S / LANDSLOW_FACTOR) return LANDSLOW_MOST_S;
    if (middle <= LANDSLOW_LEAST_S / LANDSLOW_FACTOR) return LANDSLOW_LEAST_S;
    return middle * LANDSLOW_FACTOR;
}
