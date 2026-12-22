#include "systems/desk/work/catalog/work_catalog.h"

static const ev_field work_step_class_fields[] = {
    {.name = "retention_class", .scalar = EV_U8, .offset = offsetof(work_step_class, retention_class),
     .count = 1, .bounded = true, .low = WORK_RETENTION_KEEP, .high = WORK_RETENTION_MAX},
};

static const ev_field work_step_classes_set_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_step_classes_set, playbook_hash), .count = WORK_HASH_BYTES},
    {.name = "step_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(work_step_classes_set, step_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_STEPS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_step_classes_set, reserved), .count = 6},
};

static const ev_field work_retention_set_fields[] = {
    {.name = "short_span_s", .scalar = EV_U32, .offset = offsetof(work_retention_set, short_span_s),
     .count = 1, .bounded = true, .low = WORK_SHORT_SPAN_MIN_S, .high = WORK_SHORT_SPAN_MAX_S},
    {.name = "keep_span_s", .scalar = EV_U32, .offset = offsetof(work_retention_set, keep_span_s),
     .count = 1, .bounded = true, .low = WORK_KEEP_SPAN_MIN_S, .high = WORK_KEEP_SPAN_MAX_S},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_retention_set, reserved), .count = 8},
};

static const ev_field work_frame_removed_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_frame_removed, frame_hash), .count = WORK_HASH_BYTES},
    {.name = "removed_time_us", .scalar = EV_I64, .offset = offsetof(work_frame_removed, removed_time_us), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_frame_removed, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_frame_removed, step_index),
     .count = 1, .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "retention_class", .scalar = EV_U8, .offset = offsetof(work_frame_removed, retention_class),
     .count = 1, .bounded = true, .low = WORK_RETENTION_KEEP, .high = WORK_RETENTION_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_frame_removed, reserved), .count = 9},
};

static const ev_field work_verify_usage_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_verify_usage, frame_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_verify_usage, run_id), .count = 1},
    {.name = "tokens_in", .scalar = EV_U32, .offset = offsetof(work_verify_usage, tokens_in), .count = 1},
    {.name = "tokens_out", .scalar = EV_U32, .offset = offsetof(work_verify_usage, tokens_out), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_verify_usage, step_index),
     .count = 1, .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_verify_usage, question_code),
     .count = 1, .bounded = true, .low = WORK_QID_SESSION_ALIVE, .high = WORK_QID_MAX},
    {.name = "answer_code", .scalar = EV_U8, .offset = offsetof(work_verify_usage, answer_code),
     .count = 1, .bounded = true, .low = WORK_VERIFY_YES, .high = WORK_VERIFY_MAX},
};

const ev_entry work_step_classes_set_entry = {
    .name = "work.step_classes_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_step_classes_set), .fields = work_step_classes_set_fields,
    .field_count = sizeof work_step_classes_set_fields / sizeof work_step_classes_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_STEP_CLASSES_TAIL_MAX,
    .tail_record_bytes = sizeof(work_step_class), .tail_fields = work_step_class_fields,
    .tail_field_count = sizeof work_step_class_fields / sizeof work_step_class_fields[0]};

const ev_entry work_retention_set_entry = {
    .name = "work.retention_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_retention_set), .fields = work_retention_set_fields,
    .field_count = sizeof work_retention_set_fields / sizeof work_retention_set_fields[0]};

const ev_entry work_frame_removed_entry = {
    .name = "work.frame_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_frame_removed), .fields = work_frame_removed_fields,
    .field_count = sizeof work_frame_removed_fields / sizeof work_frame_removed_fields[0]};

const ev_entry work_verify_usage_entry = {
    .name = "work.verify_usage", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_verify_usage), .fields = work_verify_usage_fields,
    .field_count = sizeof work_verify_usage_fields / sizeof work_verify_usage_fields[0]};
