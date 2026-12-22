#include "systems/desk/work/catalog/work_catalog.h"

static const ev_field work_typed_content_fields[] = {
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_typed_content, content_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_typed_content, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_typed_content, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_typed_content, reserved), .count = 2},
};

static const ev_field work_field_ref_fields[] = {
    {.name = "field_hash", .scalar = EV_U8, .offset = offsetof(work_field_ref, field_hash), .count = WORK_HASH_BYTES},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_field_ref, field_code), .count = 1,
     .bounded = true, .low = WORK_FIELD_TITLE, .high = WORK_FIELD_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_field_ref, reserved), .count = 7},
};

static const ev_field work_preview_fields_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_preview_fields, frame_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_preview_fields, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_preview_fields, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "field_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(work_preview_fields, field_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_PREVIEW_FIELDS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_preview_fields, reserved), .count = 8},
};

static const ev_field work_preview_asked_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_preview_asked, frame_hash), .count = WORK_HASH_BYTES},
    {.name = "field_hash", .scalar = EV_U8, .offset = offsetof(work_preview_asked, field_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_preview_asked, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_preview_asked, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_preview_asked, question_code), .count = 1,
     .bounded = true, .low = WORK_QID_SESSION_ALIVE, .high = WORK_QID_MAX},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_preview_asked, field_code), .count = 1,
     .bounded = true, .low = WORK_FIELD_TITLE, .high = WORK_FIELD_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_preview_asked, reserved), .count = 8},
};

static const ev_field work_preview_ended_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_preview_ended, frame_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_preview_ended, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_preview_ended, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "passed", .scalar = EV_U8, .offset = offsetof(work_preview_ended, passed), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_preview_ended, stop_reason), .count = 1,
     .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_preview_ended, field_code), .count = 1,
     .bounded = true, .low = WORK_FIELD_NONE, .high = WORK_FIELD_MAX},
    {.name = "fields_checked", .scalar = EV_U8, .offset = offsetof(work_preview_ended, fields_checked), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PREVIEW_FIELDS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_preview_ended, reserved), .count = 6},
};

static const ev_field work_gate_result_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_gate_result, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_gate_result, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_gate_result, frame_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_gate_result, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_gate_result, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_gate_result, result), .count = 1,
     .bounded = true, .low = WORK_GATE_RES_OPENED, .high = WORK_GATE_RES_MAX},
    {.name = "refuse_reason", .scalar = EV_U8, .offset = offsetof(work_gate_result, refuse_reason), .count = 1,
     .bounded = true, .low = WORK_GATE_SUB_NONE, .high = WORK_GATE_SUB_MAX},
    {.name = "next_action", .scalar = EV_U8, .offset = offsetof(work_gate_result, next_action), .count = 1,
     .bounded = true, .low = WORK_NEXT_NONE, .high = WORK_NEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_gate_result, reserved), .count = 7},
};

static const ev_field work_rb_step_fields[] = {
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(work_step, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(work_step, pos_y), .count = 1},
    {.name = "cap_ticks", .scalar = EV_U32, .offset = offsetof(work_step, cap_ticks), .count = 1},
    {.name = "max_repeats", .scalar = EV_U32, .offset = offsetof(work_step, max_repeats), .count = 1},
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(work_step, key_code), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(work_step, kind), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_step, flags), .count = 1},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_step, question_code), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_step, reserved), .count = 3},
    {.name = "target", .scalar = EV_CHAR, .offset = offsetof(work_step, target), .count = WORK_NAME_BYTES},
    {.name = "text_ref", .scalar = EV_CHAR, .offset = offsetof(work_step, text_ref), .count = WORK_NAME_BYTES},
    {.name = "landmark", .scalar = EV_CHAR, .offset = offsetof(work_step, landmark), .count = WORK_NAME_BYTES},
};

static const ev_field work_readback_loaded_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_readback_loaded, playbook_hash), .count = WORK_HASH_BYTES},
    {.name = "max_tries", .scalar = EV_U16, .offset = offsetof(work_readback_loaded, max_tries), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_TRIES_MAX},
    {.name = "spacing_ticks", .scalar = EV_U16, .offset = offsetof(work_readback_loaded, spacing_ticks), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_SPACING_MAX},
    {.name = "step_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(work_readback_loaded, step_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_READBACK_STEPS_MAX},
    {.name = "address_step", .scalar = EV_U16, .offset = offsetof(work_readback_loaded, address_step), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_STEPS_MAX - 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_readback_loaded, reserved), .count = 8},
};

static const ev_field work_readback_started_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_readback_started, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_readback_started, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_readback_started, run_id), .count = 1},
    {.name = "try_index", .scalar = EV_U16, .offset = offsetof(work_readback_started, try_index), .count = 1,
     .bounded = true, .low = 1, .high = WORK_READBACK_TRIES_MAX},
    {.name = "max_tries", .scalar = EV_U16, .offset = offsetof(work_readback_started, max_tries), .count = 1,
     .bounded = true, .low = 1, .high = WORK_READBACK_TRIES_MAX},
    {.name = "trigger", .scalar = EV_U8, .offset = offsetof(work_readback_started, trigger), .count = 1,
     .bounded = true, .low = WORK_RB_TRIGGER_SUBMIT, .high = WORK_RB_TRIGGER_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_readback_started, reserved), .count = 7},
};

static const ev_field work_readback_address_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_readback_address, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_readback_address, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_STEPS_MAX - 1},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_readback_address, url_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_URL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_readback_address, reserved), .count = 8},
};

static const ev_field work_readback_ended_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_readback_ended, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_readback_ended, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_readback_ended, frame_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_readback_ended, run_id), .count = 1},
    {.name = "tries_done", .scalar = EV_U16, .offset = offsetof(work_readback_ended, tries_done), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_TRIES_MAX},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_readback_ended, url_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_URL_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_readback_ended, result), .count = 1,
     .bounded = true, .low = WORK_RB_RES_LIVE, .high = WORK_RB_RES_MAX},
    {.name = "next_action", .scalar = EV_U8, .offset = offsetof(work_readback_ended, next_action), .count = 1,
     .bounded = true, .low = WORK_NEXT_NONE, .high = WORK_NEXT_MAX},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_readback_ended, stop_reason), .count = 1,
     .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_readback_ended, reserved), .count = 5},
};

const ev_entry work_typed_content_entry = { .name = "work.typed_content", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_typed_content), .fields = work_typed_content_fields,
    .field_count = sizeof work_typed_content_fields / sizeof work_typed_content_fields[0]};

const ev_entry work_preview_fields_entry = { .name = "work.preview_fields", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_preview_fields), .fields = work_preview_fields_fields,
    .field_count = sizeof work_preview_fields_fields / sizeof work_preview_fields_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_PREVIEW_TAIL_MAX,
    .tail_record_bytes = sizeof(work_field_ref), .tail_fields = work_field_ref_fields,
    .tail_field_count = sizeof work_field_ref_fields / sizeof work_field_ref_fields[0]};

const ev_entry work_preview_asked_entry = { .name = "work.preview_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_preview_asked), .fields = work_preview_asked_fields,
    .field_count = sizeof work_preview_asked_fields / sizeof work_preview_asked_fields[0]};

const ev_entry work_preview_ended_entry = { .name = "work.preview_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_preview_ended), .fields = work_preview_ended_fields,
    .field_count = sizeof work_preview_ended_fields / sizeof work_preview_ended_fields[0]};

const ev_entry work_gate_result_entry = { .name = "work.gate_result", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_gate_result), .fields = work_gate_result_fields,
    .field_count = sizeof work_gate_result_fields / sizeof work_gate_result_fields[0]};

const ev_entry work_readback_loaded_entry = { .name = "work.readback_loaded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_loaded), .fields = work_readback_loaded_fields,
    .field_count = sizeof work_readback_loaded_fields / sizeof work_readback_loaded_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_READBACK_TAIL_MAX,
    .tail_record_bytes = sizeof(work_step), .tail_fields = work_rb_step_fields,
    .tail_field_count = sizeof work_rb_step_fields / sizeof work_rb_step_fields[0]};

const ev_entry work_readback_started_entry = { .name = "work.readback_started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_started), .fields = work_readback_started_fields,
    .field_count = sizeof work_readback_started_fields / sizeof work_readback_started_fields[0]};

const ev_entry work_readback_address_entry = { .name = "work.readback_address", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_address), .fields = work_readback_address_fields,
    .field_count = sizeof work_readback_address_fields / sizeof work_readback_address_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORK_READBACK_URL_MAX};

const ev_entry work_readback_ended_entry = { .name = "work.readback_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_ended), .fields = work_readback_ended_fields,
    .field_count = sizeof work_readback_ended_fields / sizeof work_readback_ended_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORK_READBACK_URL_MAX};
