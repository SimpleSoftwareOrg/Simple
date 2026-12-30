#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/fillrule/fillrule.h"
#include "lib/ds/fillrule/src/fillrule_internal.h"

enum { END_SAMPLES = 2, MEDIAN_HALVES = 2 };

static const fillrule_sample *sample_at(const fillrule *disk, uint64_t number) {
    return &disk->samples[number % FILLRULE_SAMPLES];
}

static uint64_t first_of(const fillrule *disk, uint64_t window_s) {
    uint64_t number = disk->entered > FILLRULE_SAMPLES ? disk->entered - FILLRULE_SAMPLES : 0;
    while (number < disk->entered && disk->looked_s - sample_at(disk, number)->at_s > window_s) number++;
    return number;
}

static uint64_t rank_of(const fillrule *disk, uint64_t first, uint64_t number) {
    uint64_t own = sample_at(disk, number)->loss_per_s;
    uint64_t rank = 0;
    for (uint64_t index = first + 1; index < disk->entered; index++) {
        uint64_t other = sample_at(disk, index)->loss_per_s;
        if (other < own || (other == own && index < number)) rank++;
    }
    return rank;
}

static bool is_long_enough(const fillrule *disk) {
    const fillrule_sample *oldest = sample_at(disk, first_of(disk, FILLRULE_WINDOW_S));
    return sample_at(disk, disk->entered - 1)->at_s - oldest->at_s >= FILLRULE_SPAN_LEAST_S;
}

fillrule_pace fillrule_pace_of(const fillrule *disk, uint64_t window_s) {
    uint64_t first = first_of(disk, window_s);
    uint64_t number = first + 1;
    uint64_t wanted = 0;
    if (disk->entered - first <= FILLRULE_CHANGES_LEAST) return (fillrule_pace){0, false};
    if (!is_long_enough(disk)) return (fillrule_pace){0, false};
    wanted = (disk->entered - first - END_SAMPLES) / MEDIAN_HALVES;
    while (rank_of(disk, first, number) != wanted) number++;
    return (fillrule_pace){sample_at(disk, number)->loss_per_s, true};
}
