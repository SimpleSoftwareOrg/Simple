#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_SCREEN_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_SCREEN_SCOPE = 2,
    WORK_FRAMECHECK_WANTED = WORK_SCREEN_SCOPE * EV_SCOPE_KINDS + 81,
    WORK_FRAMECHECK_DONE = WORK_SCREEN_SCOPE * EV_SCOPE_KINDS + 82,
    WORK_SCREEN_CHECKS_LOADED = WORK_SCREEN_SCOPE * EV_SCOPE_KINDS + 83
};

enum {
    WORK_SCREEN_CHECK_BYTES = 48,
    WORK_SCREEN_CHECKS_LOADED_BYTES = 40,
    WORK_SCREEN_CHECKS_MAX = 128,
    WORK_SCREEN_CHECKS_TAIL_MAX = 6144,
    WORK_SCREEN_FRAME_WIDTH = 1280,
    WORK_SCREEN_FRAME_HEIGHT = 800,
    WORK_SCREEN_TOL_PCT_MAX = 100,
    WORK_SCREEN_KIND_HASH = 1,
    WORK_SCREEN_KIND_CROP = 2
};

typedef struct work_screen_check {
    uint16_t step_index;
    uint8_t kind;
    uint8_t tol_pct;
    uint8_t delta;
    uint8_t reserved[3];
    uint16_t left;
    uint16_t top;
    uint16_t width;
    uint16_t height;
    uint8_t ref_hash[EV_BLOB_HASH_BYTES];
} work_screen_check;

typedef struct work_screen_checks_loaded {
    uint8_t playbook_hash[EV_BLOB_HASH_BYTES];
    uint16_t record_count;
    uint8_t reserved[6];
} work_screen_checks_loaded;

extern const ev_entry work_screen_checks_loaded_entry;

__attribute__((warn_unused_result)) bool work_screen_checks_valid(const unsigned char *payload, uint32_t length);

#endif
