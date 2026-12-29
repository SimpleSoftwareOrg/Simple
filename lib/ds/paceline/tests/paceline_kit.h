#ifndef LIB_DS_PACELINE_TESTS_PACELINE_KIT_H
#define LIB_DS_PACELINE_TESTS_PACELINE_KIT_H

#include <stdint.h>

#include "lib/ds/paceline/paceline.h"

enum { KIT_LENGTH_HOURS = 168, KIT_LENGTH_MINUTES = 10080 };

__attribute__((warn_unused_result)) int64_t paceline_kit_at(int64_t minutes);
__attribute__((warn_unused_result)) paceline_reading paceline_kit_reading(int64_t minutes, uint32_t used_ppm, uint64_t pace_ppm_per_hour);

#endif
