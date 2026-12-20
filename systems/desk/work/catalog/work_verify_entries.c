#include "systems/desk/work/catalog/work_catalog.h"

_Static_assert(sizeof(work_typed_content) == WORK_TYPED_CONTENT_BYTES, "typed_content is 40 bytes");
_Static_assert(offsetof(work_typed_content, run_id) == 32, "typed_content.run_id at 32");
_Static_assert(offsetof(work_typed_content, step_index) == 36, "typed_content.step_index at 36");
_Static_assert(offsetof(work_typed_content, reserved) == 38, "typed_content.reserved at 38");
_Static_assert(sizeof(work_field_ref) == WORK_FIELD_REF_BYTES, "field_ref is 40 bytes");
_Static_assert(offsetof(work_field_ref, field_code) == 32, "field_ref.field_code at 32");
_Static_assert(offsetof(work_field_ref, reserved) == 33, "field_ref.reserved at 33");
_Static_assert(sizeof(work_preview_fields) == WORK_PREVIEW_FIELDS_BYTES, "preview_fields is 48 bytes");
_Static_assert(offsetof(work_preview_fields, run_id) == 32, "preview_fields.run_id at 32");
_Static_assert(offsetof(work_preview_fields, step_index) == 36, "preview_fields.step_index at 36");
_Static_assert(offsetof(work_preview_fields, field_count) == 38, "preview_fields.field_count at 38");
_Static_assert(offsetof(work_preview_fields, reserved) == 40, "preview_fields.reserved at 40");
_Static_assert(sizeof(work_preview_asked) == WORK_PREVIEW_ASKED_BYTES, "preview_asked is 80 bytes");
_Static_assert(offsetof(work_preview_asked, field_hash) == 32, "preview_asked.field_hash at 32");
_Static_assert(offsetof(work_preview_asked, run_id) == 64, "preview_asked.run_id at 64");
_Static_assert(offsetof(work_preview_asked, step_index) == 68, "preview_asked.step_index at 68");
_Static_assert(offsetof(work_preview_asked, question_code) == 70, "preview_asked.question_code at 70");
_Static_assert(offsetof(work_preview_asked, field_code) == 71, "preview_asked.field_code at 71");
_Static_assert(offsetof(work_preview_asked, reserved) == 72, "preview_asked.reserved at 72");
_Static_assert(sizeof(work_preview_ended) == WORK_PREVIEW_ENDED_BYTES, "preview_ended is 48 bytes");
_Static_assert(offsetof(work_preview_ended, run_id) == 32, "preview_ended.run_id at 32");
_Static_assert(offsetof(work_preview_ended, step_index) == 36, "preview_ended.step_index at 36");
_Static_assert(offsetof(work_preview_ended, passed) == 38, "preview_ended.passed at 38");
_Static_assert(offsetof(work_preview_ended, stop_reason) == 39, "preview_ended.stop_reason at 39");
_Static_assert(offsetof(work_preview_ended, field_code) == 40, "preview_ended.field_code at 40");
_Static_assert(offsetof(work_preview_ended, fields_checked) == 41, "preview_ended.fields_checked at 41");
_Static_assert(offsetof(work_preview_ended, reserved) == 42, "preview_ended.reserved at 42");
_Static_assert(sizeof(work_gate_result) == WORK_GATE_RESULT_BYTES, "gate_result is 80 bytes");
_Static_assert(offsetof(work_gate_result, pub_id) == 16, "gate_result.pub_id at 16");
_Static_assert(offsetof(work_gate_result, frame_hash) == 32, "gate_result.frame_hash at 32");
_Static_assert(offsetof(work_gate_result, run_id) == 64, "gate_result.run_id at 64");
_Static_assert(offsetof(work_gate_result, step_index) == 68, "gate_result.step_index at 68");
_Static_assert(offsetof(work_gate_result, result) == 70, "gate_result.result at 70");
_Static_assert(offsetof(work_gate_result, refuse_reason) == 71, "gate_result.refuse_reason at 71");
_Static_assert(offsetof(work_gate_result, next_action) == 72, "gate_result.next_action at 72");
_Static_assert(offsetof(work_gate_result, reserved) == 73, "gate_result.reserved at 73");
_Static_assert(sizeof(work_readback_loaded) == WORK_READBACK_LOADED_BYTES, "readback_loaded is 48 bytes");
_Static_assert(offsetof(work_readback_loaded, max_tries) == 32, "readback_loaded.max_tries at 32");
_Static_assert(offsetof(work_readback_loaded, spacing_ticks) == 34, "readback_loaded.spacing_ticks at 34");
_Static_assert(offsetof(work_readback_loaded, step_count) == 36, "readback_loaded.step_count at 36");
_Static_assert(offsetof(work_readback_loaded, address_step) == 38, "readback_loaded.address_step at 38");
_Static_assert(offsetof(work_readback_loaded, reserved) == 40, "readback_loaded.reserved at 40");
_Static_assert(sizeof(work_readback_started) == WORK_READBACK_STARTED_BYTES, "readback_started is 48 bytes");
_Static_assert(offsetof(work_readback_started, pub_id) == 16, "readback_started.pub_id at 16");
_Static_assert(offsetof(work_readback_started, run_id) == 32, "readback_started.run_id at 32");
_Static_assert(offsetof(work_readback_started, try_index) == 36, "readback_started.try_index at 36");
_Static_assert(offsetof(work_readback_started, max_tries) == 38, "readback_started.max_tries at 38");
_Static_assert(offsetof(work_readback_started, trigger) == 40, "readback_started.trigger at 40");
_Static_assert(offsetof(work_readback_started, reserved) == 41, "readback_started.reserved at 41");
_Static_assert(sizeof(work_readback_address) == WORK_READBACK_ADDRESS_BYTES, "readback_address is 16 bytes");
_Static_assert(offsetof(work_readback_address, step_index) == 4, "readback_address.step_index at 4");
_Static_assert(offsetof(work_readback_address, url_bytes) == 6, "readback_address.url_bytes at 6");
_Static_assert(offsetof(work_readback_address, reserved) == 8, "readback_address.reserved at 8");
_Static_assert(sizeof(work_readback_ended) == WORK_READBACK_ENDED_BYTES, "readback_ended is 80 bytes");
_Static_assert(offsetof(work_readback_ended, pub_id) == 16, "readback_ended.pub_id at 16");
_Static_assert(offsetof(work_readback_ended, frame_hash) == 32, "readback_ended.frame_hash at 32");
_Static_assert(offsetof(work_readback_ended, run_id) == 64, "readback_ended.run_id at 64");
_Static_assert(offsetof(work_readback_ended, tries_done) == 68, "readback_ended.tries_done at 68");
_Static_assert(offsetof(work_readback_ended, url_bytes) == 70, "readback_ended.url_bytes at 70");
_Static_assert(offsetof(work_readback_ended, result) == 72, "readback_ended.result at 72");
_Static_assert(offsetof(work_readback_ended, next_action) == 73, "readback_ended.next_action at 73");
_Static_assert(offsetof(work_readback_ended, stop_reason) == 74, "readback_ended.stop_reason at 74");
_Static_assert(offsetof(work_readback_ended, reserved) == 75, "readback_ended.reserved at 75");

static const ev_field work_typed_content_fields[] = {
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_typed_content, content_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_typed_content, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_typed_content, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_typed_content, reserved), .count = 2},
};

static const ev_field work_field_ref_fields[] = {
    {.name = "field_hash", .scalar = EV_U8, .offset = offsetof(work_field_ref, field_hash),
     .count = WORK_HASH_BYTES},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_field_ref, field_code), .count = 1,
     .bounded = true, .low = WORK_FIELD_TITLE, .high = WORK_FIELD_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_field_ref, reserved), .count = 7},
};

static const ev_field work_preview_fields_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_preview_fields, frame_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_preview_fields, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_preview_fields, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "field_count", .scalar = EV_U16, .role = EV_TAIL_COUNT,
     .offset = offsetof(work_preview_fields, field_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_PREVIEW_FIELDS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_preview_fields, reserved), .count = 8},
};

static const ev_field work_preview_asked_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_preview_asked, frame_hash),
     .count = WORK_HASH_BYTES},
    {.name = "field_hash", .scalar = EV_U8, .offset = offsetof(work_preview_asked, field_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_preview_asked, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_preview_asked, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_preview_asked, question_code), .count = 1,
     .bounded = true, .low = WORK_QID_SESSION_ALIVE, .high = WORK_QID_MAX},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_preview_asked, field_code), .count = 1,
     .bounded = true, .low = WORK_FIELD_TITLE, .high = WORK_FIELD_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_preview_asked, reserved), .count = 8},
};

static const ev_field work_preview_ended_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_preview_ended, frame_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_preview_ended, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_preview_ended, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "passed", .scalar = EV_U8, .offset = offsetof(work_preview_ended, passed), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_preview_ended, stop_reason), .count = 1,
     .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_preview_ended, field_code), .count = 1,
     .bounded = true, .low = WORK_FIELD_NONE, .high = WORK_FIELD_MAX},
    {.name = "fields_checked", .scalar = EV_U8, .offset = offsetof(work_preview_ended, fields_checked), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PREVIEW_FIELDS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_preview_ended, reserved), .count = 6},
};

static const ev_field work_gate_result_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_gate_result, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_gate_result, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_gate_result, frame_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_gate_result, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_gate_result, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_gate_result, result), .count = 1,
     .bounded = true, .low = WORK_GATE_RES_OPENED, .high = WORK_GATE_RES_MAX},
    {.name = "refuse_reason", .scalar = EV_U8, .offset = offsetof(work_gate_result, refuse_reason), .count = 1,
     .bounded = true, .low = WORK_GATE_SUB_NONE, .high = WORK_GATE_SUB_MAX},
    {.name = "next_action", .scalar = EV_U8, .offset = offsetof(work_gate_result, next_action), .count = 1,
     .bounded = true, .low = WORK_NEXT_NONE, .high = WORK_NEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_gate_result, reserved), .count = 7},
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
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_readback_loaded, playbook_hash),
     .count = WORK_HASH_BYTES},
    {.name = "max_tries", .scalar = EV_U16, .offset = offsetof(work_readback_loaded, max_tries), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_TRIES_MAX},
    {.name = "spacing_ticks", .scalar = EV_U16, .offset = offsetof(work_readback_loaded, spacing_ticks), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_SPACING_MAX},
    {.name = "step_count", .scalar = EV_U16, .role = EV_TAIL_COUNT,
     .offset = offsetof(work_readback_loaded, step_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_READBACK_STEPS_MAX},
    {.name = "address_step", .scalar = EV_U16, .offset = offsetof(work_readback_loaded, address_step), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_STEPS_MAX - 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_readback_loaded, reserved), .count = 8},
};

static const ev_field work_readback_started_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_readback_started, job_id),
     .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_readback_started, pub_id),
     .count = WORK_PUB_ID_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_readback_started, run_id), .count = 1},
    {.name = "try_index", .scalar = EV_U16, .offset = offsetof(work_readback_started, try_index), .count = 1,
     .bounded = true, .low = 1, .high = WORK_READBACK_TRIES_MAX},
    {.name = "max_tries", .scalar = EV_U16, .offset = offsetof(work_readback_started, max_tries), .count = 1,
     .bounded = true, .low = 1, .high = WORK_READBACK_TRIES_MAX},
    {.name = "trigger", .scalar = EV_U8, .offset = offsetof(work_readback_started, trigger), .count = 1,
     .bounded = true, .low = WORK_RB_TRIGGER_SUBMIT, .high = WORK_RB_TRIGGER_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_readback_started, reserved), .count = 7},
};

static const ev_field work_readback_address_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_readback_address, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_readback_address, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_STEPS_MAX - 1},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(work_readback_address, url_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_URL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_readback_address, reserved), .count = 8},
};

static const ev_field work_readback_ended_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_readback_ended, job_id),
     .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_readback_ended, pub_id),
     .count = WORK_PUB_ID_BYTES},
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_readback_ended, frame_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_readback_ended, run_id), .count = 1},
    {.name = "tries_done", .scalar = EV_U16, .offset = offsetof(work_readback_ended, tries_done), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_TRIES_MAX},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(work_readback_ended, url_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORK_READBACK_URL_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_readback_ended, result), .count = 1,
     .bounded = true, .low = WORK_RB_RES_LIVE, .high = WORK_RB_RES_MAX},
    {.name = "next_action", .scalar = EV_U8, .offset = offsetof(work_readback_ended, next_action), .count = 1,
     .bounded = true, .low = WORK_NEXT_NONE, .high = WORK_NEXT_MAX},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_readback_ended, stop_reason), .count = 1,
     .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_readback_ended, reserved), .count = 5},
};

const ev_entry work_typed_content_entry = {
    .name = "work.typed_content", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_typed_content), .fields = work_typed_content_fields,
    .field_count = sizeof work_typed_content_fields / sizeof work_typed_content_fields[0]};

const ev_entry work_preview_fields_entry = {
    .name = "work.preview_fields", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_preview_fields), .fields = work_preview_fields_fields,
    .field_count = sizeof work_preview_fields_fields / sizeof work_preview_fields_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_PREVIEW_TAIL_MAX,
    .tail_record_bytes = sizeof(work_field_ref), .tail_fields = work_field_ref_fields,
    .tail_field_count = sizeof work_field_ref_fields / sizeof work_field_ref_fields[0]};

const ev_entry work_preview_asked_entry = {
    .name = "work.preview_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_preview_asked), .fields = work_preview_asked_fields,
    .field_count = sizeof work_preview_asked_fields / sizeof work_preview_asked_fields[0]};

const ev_entry work_preview_ended_entry = {
    .name = "work.preview_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_preview_ended), .fields = work_preview_ended_fields,
    .field_count = sizeof work_preview_ended_fields / sizeof work_preview_ended_fields[0]};

const ev_entry work_gate_result_entry = {
    .name = "work.gate_result", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_gate_result), .fields = work_gate_result_fields,
    .field_count = sizeof work_gate_result_fields / sizeof work_gate_result_fields[0]};

const ev_entry work_readback_loaded_entry = {
    .name = "work.readback_loaded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_loaded), .fields = work_readback_loaded_fields,
    .field_count = sizeof work_readback_loaded_fields / sizeof work_readback_loaded_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_READBACK_TAIL_MAX,
    .tail_record_bytes = sizeof(work_step), .tail_fields = work_rb_step_fields,
    .tail_field_count = sizeof work_rb_step_fields / sizeof work_rb_step_fields[0]};

const ev_entry work_readback_started_entry = {
    .name = "work.readback_started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_started), .fields = work_readback_started_fields,
    .field_count = sizeof work_readback_started_fields / sizeof work_readback_started_fields[0]};

const ev_entry work_readback_address_entry = {
    .name = "work.readback_address", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_address), .fields = work_readback_address_fields,
    .field_count = sizeof work_readback_address_fields / sizeof work_readback_address_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORK_READBACK_URL_MAX};

const ev_entry work_readback_ended_entry = {
    .name = "work.readback_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_readback_ended), .fields = work_readback_ended_fields,
    .field_count = sizeof work_readback_ended_fields / sizeof work_readback_ended_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORK_READBACK_URL_MAX};
