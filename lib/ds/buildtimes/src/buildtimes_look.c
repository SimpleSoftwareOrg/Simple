#include <stdint.h>

#include "lib/ds/buildtimes/buildtimes.h"

enum { SPLIT_HALVES = 2 };

enum { WHOLE_PERMILLE = 1000, NINE = 9, TEN = 10 };

static uint32_t up_to(const buildtimes_series *series, uint32_t time_ms) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < series->count; index++) found += series->times_ms[index] <= time_ms ? 1u : 0u;
    return found;
}

static uint32_t at_place(const buildtimes_series *series, uint32_t place) {
    uint32_t low = 0;
    uint32_t high = UINT32_MAX;
    while (low < high) {
        uint32_t half = low + (high - low) / SPLIT_HALVES;
        if (up_to(series, half) >= place) {
            high = half;
        } else {
            low = half + 1u;
        }
    }
    return low;
}

buildtimes_answer buildtimes_look(const buildtimes_series *series) {
    buildtimes_answer answer = {.faults = series->faults, .count = series->count};
    if (series->count < BUILDTIMES_ENOUGH) return answer;
    answer.state = series->missed ? BUILDTIMES_MISSED : BUILDTIMES_REACHED;
    answer.missed_since_ms = series->missed_since_ms;
    answer.share_permille = series->within * WHOLE_PERMILLE / series->count;
    answer.middle_ms = at_place(series, (series->count + 1u) / SPLIT_HALVES);
    answer.nine_of_ten_ms = at_place(series, (series->count * NINE + NINE) / TEN);
    return answer;
}
