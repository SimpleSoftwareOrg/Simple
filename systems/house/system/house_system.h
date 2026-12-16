#ifndef SYSTEMS_HOUSE_SYSTEM_HOUSE_SYSTEM_H
#define SYSTEMS_HOUSE_SYSTEM_HOUSE_SYSTEM_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    HOUSE_SYSTEM_NUMBER = 6,
    HOUSE_KNOWHOW_SLOT = 1,
    HOUSE_KNOWHOW_INSTANCES = 7,
    HOUSE_CASES_SLOT = 2,
    HOUSE_CASES_INSTANCES = 10,
    HOUSE_SHARED_INSTANCES = 1,
    HOUSE_STEP_BYTES = 1048576,
    HOUSE_INBOX_BYTES = 8192,
    HOUSE_INBOX_INPUTS = 4
};

typedef struct house_export_ask {
    uint32_t case_id;
    uint32_t editor;
} house_export_ask;

typedef struct house_export {
    uint32_t len;
    uint8_t outcome;
    uint8_t reserved[3];
} house_export;

extern const ev_system house_system;

uint32_t house_media_fate(const void *context, const unsigned char *hash);
house_export house_export_make(const house_export_ask *ask, unsigned char *bytes, uint32_t capacity);

#endif
