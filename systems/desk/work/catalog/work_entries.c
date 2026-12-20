#include "systems/desk/work/catalog/work_catalog.h"

static const ev_field work_step_fields[] = {
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(work_step, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(work_step, pos_y), .count = 1},
    {.name = "cap_ticks", .scalar = EV_U32, .offset = offsetof(work_step, cap_ticks), .count = 1},
    {.name = "max_repeats", .scalar = EV_U32, .offset = offsetof(work_step, max_repeats), .count = 1},
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(work_step, key_code), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(work_step, kind), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_step, flags), .count = 1},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_step, question_code), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_step, reserved),
     .count = 3},
    {.name = "target", .scalar = EV_CHAR, .offset = offsetof(work_step, target), .count = WORK_NAME_BYTES},
    {.name = "text_ref", .scalar = EV_CHAR, .offset = offsetof(work_step, text_ref), .count = WORK_NAME_BYTES},
    {.name = "landmark", .scalar = EV_CHAR, .offset = offsetof(work_step, landmark), .count = WORK_NAME_BYTES},
};

static const ev_field work_playbook_loaded_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_playbook_loaded, playbook_hash),
     .count = WORK_HASH_BYTES},
    {.name = "wait_budget_ticks", .scalar = EV_U32, .offset = offsetof(work_playbook_loaded, wait_budget_ticks),
     .count = 1},
    {.name = "step_cap", .scalar = EV_U32, .offset = offsetof(work_playbook_loaded, step_cap), .count = 1},
    {.name = "step_count", .scalar = EV_U16, .role = EV_TAIL_COUNT,
     .offset = offsetof(work_playbook_loaded, step_count), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEPS_MAX},
    {.name = "gate_step", .scalar = EV_U16, .offset = offsetof(work_playbook_loaded, gate_step), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_playbook_loaded, reserved),
     .count = 4},
};

static const ev_field work_run_wanted_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_run_wanted, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_run_wanted, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_run_wanted, playbook_hash),
     .count = WORK_HASH_BYTES},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_run_wanted, content_hash),
     .count = WORK_HASH_BYTES},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_run_wanted, site_id), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_run_wanted, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_run_wanted, reserved),
     .count = 5},
};

static const ev_field work_run_started_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_run_started, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_run_started, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_run_started, playbook_hash),
     .count = WORK_HASH_BYTES},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_run_started, content_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_run_started, run_id), .count = 1},
    {.name = "step_count", .scalar = EV_U16, .offset = offsetof(work_run_started, step_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_STEPS_MAX},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_run_started, site_id), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_run_started, flags), .count = 1,
     .bounded = true, .low = 0, .high = WORK_RUN_FLAG_MASK},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_run_started, reserved),
     .count = 7},
};

static const ev_field work_step_started_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_step_started, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_step_started, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "step_kind", .scalar = EV_U8, .offset = offsetof(work_step_started, step_kind), .count = 1,
     .bounded = true, .low = WORK_STEP_MOVE, .high = WORK_STEP_MAX},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(work_step_started, phase), .count = 1,
     .bounded = true, .low = WORK_PHASE_ACT, .high = WORK_PHASE_MAX},
    {.name = "attempt", .scalar = EV_U32, .offset = offsetof(work_step_started, attempt), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_step_started, reserved),
     .count = 4},
};

static const ev_field work_step_ended_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_step_ended, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_step_ended, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_step_ended, result), .count = 1,
     .bounded = true, .low = WORK_STEP_RES_OK, .high = WORK_STEP_RES_MAX},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_step_ended, stop_reason), .count = 1,
     .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_step_ended, reserved),
     .count = 8},
};

static const ev_field work_verify_asked_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_verify_asked, frame_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_verify_asked, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_verify_asked, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_verify_asked, question_code), .count = 1,
     .bounded = true, .low = WORK_QID_SESSION_ALIVE, .high = WORK_QID_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_verify_asked, reserved),
     .count = 9},
};

static const ev_field work_verify_answered_fields[] = {
    {.name = "frame_hash", .scalar = EV_U8, .offset = offsetof(work_verify_answered, frame_hash),
     .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_verify_answered, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_verify_answered, step_index), .count = 1},
    {.name = "point_x", .scalar = EV_U16, .offset = offsetof(work_verify_answered, point_x), .count = 1},
    {.name = "point_y", .scalar = EV_U16, .offset = offsetof(work_verify_answered, point_y), .count = 1},
    {.name = "question_code", .scalar = EV_U8, .offset = offsetof(work_verify_answered, question_code), .count = 1},
    {.name = "answer_code", .scalar = EV_U8, .offset = offsetof(work_verify_answered, answer_code), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_verify_answered, reserved),
     .count = 4},
};

static const ev_field work_gate_opened_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_gate_opened, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_gate_opened, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_gate_opened, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_gate_opened, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_gate_opened, reserved),
     .count = 2},
};

static const ev_field work_gate_refused_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_gate_refused, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_gate_refused, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_gate_refused, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_gate_refused, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(work_gate_refused, reason), .count = 1,
     .bounded = true, .low = WORK_GATE_REFUSE_NOT_READY, .high = WORK_GATE_REFUSE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_gate_refused, reserved),
     .count = 1},
};

static const ev_field work_run_ended_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_run_ended, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_run_ended, pub_id), .count = WORK_PUB_ID_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_run_ended, run_id), .count = 1},
    {.name = "last_step", .scalar = EV_U16, .offset = offsetof(work_run_ended, last_step), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(work_run_ended, result), .count = 1,
     .bounded = true, .low = WORK_RESULT_DONE, .high = WORK_RESULT_MAX},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_run_ended, stop_reason), .count = 1,
     .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "next_action", .scalar = EV_U8, .offset = offsetof(work_run_ended, next_action), .count = 1,
     .bounded = true, .low = WORK_NEXT_NONE, .high = WORK_NEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_run_ended, reserved),
     .count = 7},
};

static const ev_field work_rejected_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_rejected, run_id), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(work_rejected, reason), .count = 1,
     .bounded = true, .low = WORK_REJECT_BUSY, .high = WORK_REJECT_MAX},
    {.name = "detail", .scalar = EV_U16, .offset = offsetof(work_rejected, detail), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_rejected, reserved),
     .count = 8},
};

static const ev_field work_tick_fields[] = {
    {.name = "count", .scalar = EV_U32, .offset = offsetof(work_tick, count), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_tick, reserved),
     .count = 4},
};

const ev_entry work_playbook_loaded_entry = {
    .name = "work.playbook_loaded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_playbook_loaded), .fields = work_playbook_loaded_fields,
    .field_count = sizeof work_playbook_loaded_fields / sizeof work_playbook_loaded_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_PLAYBOOK_TAIL_MAX,
    .tail_record_bytes = sizeof(work_step), .tail_fields = work_step_fields,
    .tail_field_count = sizeof work_step_fields / sizeof work_step_fields[0]};

const ev_entry work_run_wanted_entry = {
    .name = "work.run_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_run_wanted), .fields = work_run_wanted_fields,
    .field_count = sizeof work_run_wanted_fields / sizeof work_run_wanted_fields[0]};

const ev_entry work_run_started_entry = {
    .name = "work.run_started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_run_started), .fields = work_run_started_fields,
    .field_count = sizeof work_run_started_fields / sizeof work_run_started_fields[0]};

const ev_entry work_step_started_entry = {
    .name = "work.step_started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_step_started), .fields = work_step_started_fields,
    .field_count = sizeof work_step_started_fields / sizeof work_step_started_fields[0]};

const ev_entry work_step_ended_entry = {
    .name = "work.step_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_step_ended), .fields = work_step_ended_fields,
    .field_count = sizeof work_step_ended_fields / sizeof work_step_ended_fields[0]};

const ev_entry work_verify_asked_entry = {
    .name = "work.verify_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_verify_asked), .fields = work_verify_asked_fields,
    .field_count = sizeof work_verify_asked_fields / sizeof work_verify_asked_fields[0]};

const ev_entry work_verify_answered_entry = {
    .name = "work.verify_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_verify_answered), .fields = work_verify_answered_fields,
    .field_count = sizeof work_verify_answered_fields / sizeof work_verify_answered_fields[0]};

const ev_entry work_gate_opened_entry = {
    .name = "work.gate_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_gate_opened), .fields = work_gate_opened_fields,
    .field_count = sizeof work_gate_opened_fields / sizeof work_gate_opened_fields[0]};

const ev_entry work_gate_refused_entry = {
    .name = "work.gate_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_gate_refused), .fields = work_gate_refused_fields,
    .field_count = sizeof work_gate_refused_fields / sizeof work_gate_refused_fields[0]};

const ev_entry work_run_ended_entry = {
    .name = "work.run_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_run_ended), .fields = work_run_ended_fields,
    .field_count = sizeof work_run_ended_fields / sizeof work_run_ended_fields[0]};

const ev_entry work_rejected_entry = {
    .name = "work.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_rejected), .fields = work_rejected_fields,
    .field_count = sizeof work_rejected_fields / sizeof work_rejected_fields[0]};

const ev_entry work_tick_entry = {
    .name = "work.tick", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_tick), .fields = work_tick_fields,
    .field_count = sizeof work_tick_fields / sizeof work_tick_fields[0]};
