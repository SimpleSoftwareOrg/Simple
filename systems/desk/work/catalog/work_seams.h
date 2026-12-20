#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_SEAMS_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_SEAMS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_SEAMS_SCOPE = 2,
    WORK_SITE_START_ALLOWED = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 39,
    WORK_TYPED_FIELDS = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 40,
    WORK_RUN_STOP_DETAIL = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 41,
    WORK_VERIFY_REPLIED = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 42,
    WORK_VERIFY_TIMEOUT_SET = WORK_SEAMS_SCOPE * EV_SCOPE_KINDS + 63
};

enum {
    WORK_SEAMS_HASH_BYTES = 32,
    WORK_SEAMS_JOB_ID_BYTES = 16,
    WORK_SEAMS_PUB_ID_BYTES = 16,
    WORK_SEAMS_FIELD_LEN_MAX = 2048,
    WORK_TYPED_FIELDS_MAX = 12,
    WORK_TYPED_FIELD_BYTES = 40,
    WORK_TYPED_FIELDS_TAIL_MAX = 480,
    WORK_SITE_START_ALLOWED_BYTES = 104,
    WORK_TYPED_FIELDS_BYTES = 48,
    WORK_RUN_STOP_DETAIL_BYTES = 16,
    WORK_VERIFY_REPLIED_BYTES = 48,
    WORK_VERIFY_TIMEOUT_SET_BYTES = 8,
    WORK_VERIFY_TIMEOUT_DEFAULT_TICKS = 5,
    WORK_VERIFY_TIMEOUT_MIN_TICKS = 1,
    WORK_VERIFY_TIMEOUT_MAX_TICKS = 60
};

enum {
    WORK_QKIND_STEP = 1,
    WORK_QKIND_PREVIEW = 2,
    WORK_QKIND_READBACK = 3,
    WORK_QKIND_MAX = 3
};

typedef struct work_site_start_allowed {
    uint8_t job_id[WORK_SEAMS_JOB_ID_BYTES];
    uint8_t pub_id[WORK_SEAMS_PUB_ID_BYTES];
    uint8_t playbook_hash[WORK_SEAMS_HASH_BYTES];
    uint8_t content_hash[WORK_SEAMS_HASH_BYTES];
    uint16_t site_id;
    uint8_t flags;
    uint8_t reserved[5];
} work_site_start_allowed;

typedef struct work_typed_field {
    uint8_t field_hash[WORK_SEAMS_HASH_BYTES];
    uint16_t field_len;
    uint8_t field_code;
    uint8_t reserved[5];
} work_typed_field;

typedef struct work_typed_fields {
    uint8_t content_hash[WORK_SEAMS_HASH_BYTES];
    uint32_t run_id;
    uint16_t step_index;
    uint16_t field_count;
    uint8_t reserved[8];
} work_typed_fields;

typedef struct work_run_stop_detail {
    uint32_t run_id;
    uint16_t step_index;
    uint16_t detail;
    uint8_t stop_reason;
    uint8_t reserved[7];
} work_run_stop_detail;

typedef struct work_verify_replied {
    uint8_t frame_hash[WORK_SEAMS_HASH_BYTES];
    uint32_t run_id;
    uint16_t step_index;
    uint16_t point_x;
    uint16_t point_y;
    uint8_t question_code;
    uint8_t answer_code;
    uint8_t question_kind;
    uint8_t reserved[3];
} work_verify_replied;

typedef struct work_verify_timeout_set {
    uint32_t timeout_ticks;
    uint8_t reserved[4];
} work_verify_timeout_set;

extern const ev_entry work_site_start_allowed_entry;
extern const ev_entry work_typed_fields_entry;
extern const ev_entry work_run_stop_detail_entry;
extern const ev_entry work_verify_replied_entry;
extern const ev_entry work_verify_timeout_set_entry;

#endif
