#ifndef SYSTEMS_HOUSE_SYSTEM_HOUSE_SYSTEM_H
#define SYSTEMS_HOUSE_SYSTEM_HOUSE_SYSTEM_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    HOUSE_SYSTEM_NUMBER = 6,
    HOUSE_KNOWHOW_SLOT = 1,
    HOUSE_KNOWHOW_INSTANCES = 7,
    HOUSE_CASES_SLOT = 2,
    HOUSE_CASES_INSTANCES = 9,
    HOUSE_CASES_MEDIA_AT = 2,
    HOUSE_SHARED_INSTANCES = 1,
    HOUSE_STEP_BYTES = 1048576,
    HOUSE_INBOX_BYTES = 8192,
    HOUSE_INBOX_INPUTS = 4
};

extern const ev_system house_system;

__attribute__((warn_unused_result)) uint32_t house_media_fate(const void *context, const unsigned char *hash);

#endif
