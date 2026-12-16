#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/notify/alerts/src/alerts_glue.h"

bool alerts_filling_of(const uint8_t subject[NOTIFY_SUBJECT_BYTES], notify_filling *filling) {
    memcpy(filling, subject, sizeof *filling);
    if (filling->places == 0u || filling->table == 0u) return false;
    if (filling->percent != NOTIFY_FILLING_LOW_PERCENT && filling->percent != NOTIFY_FILLING_HIGH_PERCENT) return false;
    return alerts_all_zero(filling->reserved, sizeof filling->reserved);
}
