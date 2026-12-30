#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_CONTROL_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_CONTROL_SCOPE = 2,
    WORK_CONTROL_CHECKS_LOADED = WORK_CONTROL_SCOPE * EV_SCOPE_KINDS + 84
};

enum {
    WORK_CONTROL_CHECK_BYTES = 112,
    WORK_CONTROL_CHECKS_LOADED_BYTES = 40,
    WORK_CONTROL_CHECKS_MAX = 64,
    WORK_CONTROL_CHECKS_TAIL_MAX = 7168,
    WORK_CONTROL_FRAME_WIDTH = 1280,
    WORK_CONTROL_FRAME_HEIGHT = 800,
    WORK_CONTROL_TOL_PCT_MAX = 100,
    WORK_CONTROL_LABEL_BYTES = 64,
    WORK_CONTROL_FALLBACK_NONE = 0
};

typedef struct work_control_check {
    uint16_t step_index;
    uint8_t has_crop;
    uint8_t tol_pct;
    uint8_t delta;
    uint8_t fallback_qid;
    uint8_t label_len;
    uint8_t reserved;
    uint16_t left;
    uint16_t top;
    uint16_t width;
    uint16_t height;
    uint8_t crop_hash[EV_BLOB_HASH_BYTES];
    uint8_t label[WORK_CONTROL_LABEL_BYTES];
} work_control_check;

typedef struct work_control_checks_loaded {
    uint8_t playbook_hash[EV_BLOB_HASH_BYTES];
    uint16_t record_count;
    uint8_t reserved[6];
} work_control_checks_loaded;

extern const ev_entry work_control_checks_loaded_entry;

__attribute__((warn_unused_result)) bool work_control_checks_valid(const unsigned char *payload, uint32_t length);

#endif
