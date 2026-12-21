#include "systems/desk/work/catalog/work_catalog.h"

static const ev_field work_site_start_allowed_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_site_start_allowed, job_id), .count = WORK_SEAMS_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_site_start_allowed, pub_id), .count = WORK_SEAMS_PUB_ID_BYTES},
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_site_start_allowed, playbook_hash), .count = WORK_SEAMS_HASH_BYTES},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_site_start_allowed, content_hash), .count = WORK_SEAMS_HASH_BYTES},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_site_start_allowed, site_id), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_site_start_allowed, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_start_allowed, reserved), .count = 5},
};

static const ev_field work_typed_field_fields[] = {
    {.name = "field_hash", .scalar = EV_U8, .offset = offsetof(work_typed_field, field_hash), .count = WORK_SEAMS_HASH_BYTES},
    {.name = "field_len", .scalar = EV_U16, .offset = offsetof(work_typed_field, field_len), .count = 1,
     .bounded = true, .low = 0, .high = WORK_SEAMS_FIELD_LEN_MAX},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_typed_field, field_code), .count = 1,
     .bounded = true, .low = WORK_FIELD_TITLE, .high = WORK_FIELD_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_typed_field, reserved), .count = 5},
};

static const ev_field work_typed_fields_fields[] = {
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_typed_fields, content_hash), .count = WORK_SEAMS_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_typed_fields, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_typed_fields, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "field_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(work_typed_fields, field_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_TYPED_FIELDS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_typed_fields, reserved), .count = 8},
};

static const ev_field work_run_stop_detail_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_run_stop_detail, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_run_stop_detail, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "detail", .scalar = EV_U16, .offset = offsetof(work_run_stop_detail, detail), .count = 1},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_run_stop_detail, stop_reason), .count = 1,
     .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_run_stop_detail, reserved), .count = 7},
};

static const ev_field work_verify_replied_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_verify_replied, frame_hash), .count = WORK_SEAMS_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_verify_replied, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_verify_replied, step_index), .count = 1},
    {.name = "point_x", .scalar = EV_U16, .offset = offsetof(work_verify_replied, point_x), .count = 1},
    {.name = "point_y", .scalar = EV_U16, .offset = offsetof(work_verify_replied, point_y), .count = 1},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_verify_replied, question_code), .count = 1},
    {.name = "answer_code", .scalar = EV_U8, .offset = offsetof(work_verify_replied, answer_code), .count = 1},
    {.name = "question_kind", .scalar = EV_U8, .offset = offsetof(work_verify_replied, question_kind), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_verify_replied, reserved), .count = 3},
};

const ev_entry work_site_start_allowed_entry = {
    .name = "work.site_start_allowed", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_start_allowed), .fields = work_site_start_allowed_fields,
    .field_count = sizeof work_site_start_allowed_fields / sizeof work_site_start_allowed_fields[0]};

const ev_entry work_typed_fields_entry = {
    .name = "work.typed_fields", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_typed_fields), .fields = work_typed_fields_fields,
    .field_count = sizeof work_typed_fields_fields / sizeof work_typed_fields_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_TYPED_FIELDS_TAIL_MAX,
    .tail_record_bytes = sizeof(work_typed_field), .tail_fields = work_typed_field_fields,
    .tail_field_count = sizeof work_typed_field_fields / sizeof work_typed_field_fields[0]};

const ev_entry work_run_stop_detail_entry = {
    .name = "work.run_stop_detail", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_run_stop_detail), .fields = work_run_stop_detail_fields,
    .field_count = sizeof work_run_stop_detail_fields / sizeof work_run_stop_detail_fields[0]};

const ev_entry work_verify_replied_entry = {
    .name = "work.verify_replied", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_verify_replied), .fields = work_verify_replied_fields,
    .field_count = sizeof work_verify_replied_fields / sizeof work_verify_replied_fields[0]};

_Static_assert(sizeof(work_verify_timeout_set) == WORK_VERIFY_TIMEOUT_SET_BYTES, "verify_timeout_set is 8 bytes");
_Static_assert(offsetof(work_verify_timeout_set, reserved) == 4, "verify_timeout_set.reserved at 4");

static const ev_field work_verify_timeout_set_fields[] = {
    {.name = "timeout_ticks", .scalar = EV_U32, .offset = offsetof(work_verify_timeout_set, timeout_ticks), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_verify_timeout_set, reserved), .count = 4},
};

const ev_entry work_verify_timeout_set_entry = {
    .name = "work.verify_timeout_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_verify_timeout_set), .fields = work_verify_timeout_set_fields,
    .field_count = sizeof work_verify_timeout_set_fields / sizeof work_verify_timeout_set_fields[0]};
