#include "lib/ds/paceline/tests/paceline_kit.h"

#include <stdint.h>

#include "lib/ds/paceline/paceline.h"

static const int64_t KIT_START_US = 1800000000000000;
static const int64_t KIT_MINUTE_US = 60000000;

int64_t paceline_kit_at(int64_t minutes) {
    return KIT_START_US + minutes * KIT_MINUTE_US;
}

paceline_reading paceline_kit_reading(int64_t minutes, uint32_t used_ppm, uint64_t pace_ppm_per_hour) {
    return (paceline_reading){
        .sampled_us = paceline_kit_at(minutes),
        .reset_us = paceline_kit_at(KIT_LENGTH_MINUTES),
        .length_us = KIT_LENGTH_HOURS * PACELINE_HOUR_US,
        .pace_ppm_per_hour = pace_ppm_per_hour,
        .used_ppm = used_ppm,
        .used_known = true,
        .reset_known = true,
        .pace_known = true,
    };
}
