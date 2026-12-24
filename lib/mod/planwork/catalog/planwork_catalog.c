#include "lib/mod/planwork/catalog/planwork_catalog.h"

static const ev_field planwork_work_asked_fields[] = {
    {.name = "own", .scalar = EV_U64, .offset = offsetof(planwork_work_asked, own), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "after", .scalar = EV_U64, .offset = offsetof(planwork_work_asked, after), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "kind", .scalar = EV_U64, .offset = offsetof(planwork_work_asked, kind), .count = 1},
    {.name = "inputs", .scalar = EV_U64, .offset = offsetof(planwork_work_asked, inputs), .count = 1},
    {.name = "input_bytes", .scalar = EV_U64, .offset = offsetof(planwork_work_asked, input_bytes), .count = 1},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_work_asked, item.seq), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_work_asked, item.cluster), .count = 1},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_work_asked, item.epoch), .count = 1},
    {.name = "spec_digest", .scalar = EV_U8, .offset = offsetof(planwork_work_asked, spec_digest), .count = PLANWORK_DIGEST_BYTES},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(planwork_work_asked, lines), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(planwork_work_asked, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = PLANWORK_WALL_MOST_MS},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(planwork_work_asked, place), .count = 1},
    {.name = "marks", .scalar = EV_U32, .offset = offsetof(planwork_work_asked, marks), .count = 1},
    {.name = "job_class", .scalar = EV_U32, .offset = offsetof(planwork_work_asked, job_class), .count = 1},
    {.name = "asker", .scalar = EV_U16, .offset = offsetof(planwork_work_asked, asker), .count = 1,
     .bounded = true, .low = PLANWORK_ASKER_FIRST, .high = PLANWORK_ASKER_LAST},
    {.name = "work_class", .scalar = EV_U8, .offset = offsetof(planwork_work_asked, work_class), .count = 1,
     .bounded = true, .low = PLANWORK_PURE, .high = PLANWORK_EXCLUSIVE},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(planwork_work_asked, level), .count = 1,
     .bounded = true, .low = PLANWORK_NOW, .high = PLANWORK_LATER},
    {.name = "form", .scalar = EV_U8, .offset = offsetof(planwork_work_asked, form), .count = 1,
     .bounded = true, .low = PLANWORK_STEP, .high = PLANWORK_SESSION},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_work_asked, reserved), .count = 7},
};

static const ev_field planwork_work_answered_fields[] = {
    {.name = "own", .scalar = EV_U64, .offset = offsetof(planwork_work_answered, own), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(planwork_work_answered, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "job", .scalar = EV_U64, .offset = offsetof(planwork_work_answered, job), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "last_try.seq", .scalar = EV_U64, .offset = offsetof(planwork_work_answered, last_try.seq), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "last_try.cluster", .scalar = EV_U32, .offset = offsetof(planwork_work_answered, last_try.cluster), .count = 1},
    {.name = "last_try.epoch", .scalar = EV_U32, .offset = offsetof(planwork_work_answered, last_try.epoch), .count = 1},
    {.name = "result_digest", .scalar = EV_U8, .offset = offsetof(planwork_work_answered, result_digest), .count = PLANWORK_DIGEST_BYTES},
    {.name = "code", .scalar = EV_I32, .offset = offsetof(planwork_work_answered, code), .count = 1},
    {.name = "asker", .scalar = EV_U16, .offset = offsetof(planwork_work_answered, asker), .count = 1,
     .bounded = true, .low = PLANWORK_ASKER_FIRST, .high = PLANWORK_ASKER_LAST},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(planwork_work_answered, outcome), .count = 1,
     .bounded = true, .low = PLANWORK_ENDED, .high = PLANWORK_WITHDRAWN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(planwork_work_answered, reason), .count = 1,
     .bounded = true, .low = PLANWORK_REASON_NONE, .high = PLANWORK_REASON_SPACE},
    {.name = "cause", .scalar = EV_U8, .offset = offsetof(planwork_work_answered, cause), .count = 1,
     .bounded = true, .low = 0, .high = PLANWORK_CAUSE_LAST},
    {.name = "stops", .scalar = EV_U8, .offset = offsetof(planwork_work_answered, stops), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_work_answered, reserved), .count = 6},
};

static const ev_field planwork_work_withdrawn_fields[] = {
    {.name = "own", .scalar = EV_U64, .offset = offsetof(planwork_work_withdrawn, own), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "asker", .scalar = EV_U16, .offset = offsetof(planwork_work_withdrawn, asker), .count = 1,
     .bounded = true, .low = PLANWORK_ASKER_FIRST, .high = PLANWORK_ASKER_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_work_withdrawn, reserved), .count = 6},
};

static const ev_field planwork_job_shared_fields[] = {
    {.name = "own", .scalar = EV_U64, .offset = offsetof(planwork_job_shared, own), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_job_shared, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_job_shared, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_job_shared, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "asker", .scalar = EV_U16, .offset = offsetof(planwork_job_shared, asker), .count = 1,
     .bounded = true, .low = PLANWORK_ASKER_FIRST, .high = PLANWORK_ASKER_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_job_shared, reserved), .count = 6},
};

static const ev_field planwork_limits_set_fields[] = {
    {.name = "ceiling_memory_bytes", .scalar = EV_U64, .offset = offsetof(planwork_limits_set, ceiling_memory_bytes), .count = 1},
    {.name = "reserve_memory_bytes", .scalar = EV_U64, .offset = offsetof(planwork_limits_set, reserve_memory_bytes), .count = 1},
    {.name = "reserve_disk_bytes", .scalar = EV_U64, .offset = offsetof(planwork_limits_set, reserve_disk_bytes), .count = 1},
    {.name = "reserve_cpu_milli", .scalar = EV_U32, .offset = offsetof(planwork_limits_set, reserve_cpu_milli), .count = 1},
    {.name = "idle_cpu_milli", .scalar = EV_U32, .offset = offsetof(planwork_limits_set, idle_cpu_milli), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(planwork_limits_set, person), .count = 1},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(planwork_limits_set, node), .count = 1},
    {.name = "heavy_writers", .scalar = EV_U8, .offset = offsetof(planwork_limits_set, heavy_writers), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_limits_set, reserved), .count = 9},
};

static const ev_field planwork_capacity_judged_fields[] = {
    {.name = "booked_milli", .scalar = EV_U32, .offset = offsetof(planwork_capacity_judged, booked_milli), .count = 1},
    {.name = "mean_wait_ms", .scalar = EV_U32, .offset = offsetof(planwork_capacity_judged, mean_wait_ms), .count = 1},
    {.name = "hours_left", .scalar = EV_U32, .offset = offsetof(planwork_capacity_judged, hours_left), .count = 1},
    {.name = "waiting_jobs", .scalar = EV_U32, .offset = offsetof(planwork_capacity_judged, waiting_jobs), .count = 1},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(planwork_capacity_judged, node), .count = 1},
    {.name = "dimension", .scalar = EV_U8, .offset = offsetof(planwork_capacity_judged, dimension), .count = 1,
     .bounded = true, .low = PLANWORK_MEMORY, .high = PLANWORK_NETWORK},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(planwork_capacity_judged, verdict), .count = 1,
     .bounded = true, .low = PLANWORK_ENOUGH, .high = PLANWORK_FULL_SOON},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_capacity_judged, reserved), .count = 4},
};

static const ev_field planwork_work_used_fields[] = {
    {.name = "job", .scalar = EV_U64, .offset = offsetof(planwork_work_used, job), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_work_used, item.seq), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_work_used, item.cluster), .count = 1},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_work_used, item.epoch), .count = 1},
    {.name = "processor_ms", .scalar = EV_U64, .offset = offsetof(planwork_work_used, processor_ms), .count = 1},
    {.name = "written_bytes", .scalar = EV_U64, .offset = offsetof(planwork_work_used, written_bytes), .count = 1},
    {.name = "memory_mib_s", .scalar = EV_U64, .offset = offsetof(planwork_work_used, memory_mib_s), .count = 1},
    {.name = "parts", .scalar = EV_U16, .offset = offsetof(planwork_work_used, parts), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "at_least", .scalar = EV_U8, .offset = offsetof(planwork_work_used, at_least), .count = 1,
     .bounded = true, .low = 0, .high = PLANWORK_AT_LEAST_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_work_used, reserved), .count = 5},
};

static const ev_field planwork_work_waits_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_work_waits, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_work_waits, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_work_waits, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "account_free_at_s", .scalar = EV_I64, .offset = offsetof(planwork_work_waits, account_free_at_s), .count = 1,
     .bounded = true, .low = PLANWORK_FREE_AT_NOT_KNOWN, .high = INT64_MAX},
    {.name = "runs_left", .scalar = EV_U32, .offset = offsetof(planwork_work_waits, runs_left), .count = 1},
    {.name = "job_class", .scalar = EV_U32, .offset = offsetof(planwork_work_waits, job_class), .count = 1},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(planwork_work_waits, place), .count = 1},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(planwork_work_waits, level), .count = 1,
     .bounded = true, .low = PLANWORK_NOW, .high = PLANWORK_LATER},
    {.name = "held_by", .scalar = EV_U8, .offset = offsetof(planwork_work_waits, held_by), .count = 1,
     .bounded = true, .low = PLANWORK_HELD_BY_NOTHING, .high = PLANWORK_HELD_BY_OTHER_WORK},
    {.name = "open", .scalar = EV_U8, .offset = offsetof(planwork_work_waits, open), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_work_waits, reserved), .count = 1},
};

static const ev_field planwork_day_row_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_day_row, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_day_row, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_day_row, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "start_minute", .scalar = EV_U32, .offset = offsetof(planwork_day_row, start_minute), .count = 1},
    {.name = "end_minute", .scalar = EV_U32, .offset = offsetof(planwork_day_row, end_minute), .count = 1},
    {.name = "runs_left", .scalar = EV_U32, .offset = offsetof(planwork_day_row, runs_left), .count = 1},
    {.name = "held_by", .scalar = EV_U8, .offset = offsetof(planwork_day_row, held_by), .count = 1,
     .bounded = true, .low = PLANWORK_HELD_BY_NOTHING, .high = PLANWORK_HELD_BY_MACHINE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_day_row, reserved), .count = 3},
};

static const ev_field planwork_day_planned_fields[] = {
    {.name = "day", .scalar = EV_U32, .offset = offsetof(planwork_day_planned, day), .count = 1},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(planwork_day_planned, count), .count = 1,
     .bounded = true, .low = 0, .high = PLANWORK_DAY_ROWS_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_day_planned, reserved), .count = 11},
};

static const ev_field planwork_piece_opened_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_piece_opened, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_piece_opened, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_piece_opened, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(planwork_piece_opened, lines), .count = 1},
    {.name = "days", .scalar = EV_U16, .offset = offsetof(planwork_piece_opened, days), .count = 1,
     .bounded = true, .low = 1, .high = PLANWORK_DAYS_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(planwork_piece_opened, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PLANWORK_NAME_MOST},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(planwork_piece_opened, person), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_piece_opened, reserved), .count = 4},
};

static const ev_field planwork_piece_used_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_piece_used, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_piece_used, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_piece_used, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "job", .scalar = EV_U64, .offset = offsetof(planwork_piece_used, job), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
};

static const ev_field planwork_piece_judged_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(planwork_piece_judged, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(planwork_piece_judged, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(planwork_piece_judged, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(planwork_piece_judged, verdict), .count = 1,
     .bounded = true, .low = PLANWORK_SOON, .high = PLANWORK_MAY_NOT_START},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(planwork_piece_judged, reason), .count = 1,
     .bounded = true, .low = PLANWORK_NOT_USED, .high = PLANWORK_TOO_MANY_OPEN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(planwork_piece_judged, reserved), .count = 6},
};

const ev_entry planwork_work_asked_entry = {
    .name = "planwork.work_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_work_asked),
    .fields = planwork_work_asked_fields, .field_count = sizeof planwork_work_asked_fields / sizeof planwork_work_asked_fields[0]};

const ev_entry planwork_work_answered_entry = {
    .name = "planwork.work_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_work_answered),
    .fields = planwork_work_answered_fields, .field_count = sizeof planwork_work_answered_fields / sizeof planwork_work_answered_fields[0]};

const ev_entry planwork_work_withdrawn_entry = {
    .name = "planwork.work_withdrawn", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_work_withdrawn),
    .fields = planwork_work_withdrawn_fields, .field_count = sizeof planwork_work_withdrawn_fields / sizeof planwork_work_withdrawn_fields[0]};

const ev_entry planwork_job_shared_entry = {
    .name = "planwork.job_shared", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_job_shared),
    .fields = planwork_job_shared_fields, .field_count = sizeof planwork_job_shared_fields / sizeof planwork_job_shared_fields[0]};

const ev_entry planwork_limits_set_entry = {
    .name = "planwork.limits_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_limits_set),
    .fields = planwork_limits_set_fields, .field_count = sizeof planwork_limits_set_fields / sizeof planwork_limits_set_fields[0]};

const ev_entry planwork_capacity_judged_entry = {
    .name = "planwork.capacity_judged", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_capacity_judged),
    .fields = planwork_capacity_judged_fields, .field_count = sizeof planwork_capacity_judged_fields / sizeof planwork_capacity_judged_fields[0]};

const ev_entry planwork_work_used_entry = {
    .name = "planwork.work_used", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_work_used),
    .fields = planwork_work_used_fields, .field_count = sizeof planwork_work_used_fields / sizeof planwork_work_used_fields[0]};

const ev_entry planwork_work_waits_entry = {
    .name = "planwork.work_waits", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_work_waits),
    .fields = planwork_work_waits_fields, .field_count = sizeof planwork_work_waits_fields / sizeof planwork_work_waits_fields[0]};

const ev_entry planwork_day_planned_entry = {
    .name = "planwork.day_planned", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_day_planned),
    .fields = planwork_day_planned_fields, .field_count = sizeof planwork_day_planned_fields / sizeof planwork_day_planned_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = PLANWORK_DAY_ROWS_MOST * sizeof(planwork_day_row),
    .tail_record_bytes = sizeof(planwork_day_row),
    .tail_fields = planwork_day_row_fields, .tail_field_count = sizeof planwork_day_row_fields / sizeof planwork_day_row_fields[0]};

const ev_entry planwork_piece_opened_entry = {
    .name = "planwork.piece_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_piece_opened),
    .fields = planwork_piece_opened_fields, .field_count = sizeof planwork_piece_opened_fields / sizeof planwork_piece_opened_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PLANWORK_NAME_MOST};

const ev_entry planwork_piece_used_entry = {
    .name = "planwork.piece_used", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_piece_used),
    .fields = planwork_piece_used_fields, .field_count = sizeof planwork_piece_used_fields / sizeof planwork_piece_used_fields[0]};

const ev_entry planwork_piece_judged_entry = {
    .name = "planwork.piece_judged", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(planwork_piece_judged),
    .fields = planwork_piece_judged_fields, .field_count = sizeof planwork_piece_judged_fields / sizeof planwork_piece_judged_fields[0]};

static const ev_entry *const planwork_entries[] = {
    &planwork_work_asked_entry,
    &planwork_work_answered_entry,
    &planwork_work_withdrawn_entry,
    &planwork_job_shared_entry,
    &planwork_limits_set_entry,
    &planwork_capacity_judged_entry,
    &planwork_work_used_entry,
    &planwork_work_waits_entry,
    &planwork_day_planned_entry,
    &planwork_piece_opened_entry,
    &planwork_piece_used_entry,
    &planwork_piece_judged_entry,
};

const ev_catalog planwork_library = {
    .name = "planwork",
    .scope = EV_SCOPE_LIBRARY,
    .entries = planwork_entries,
    .entry_count = sizeof planwork_entries / sizeof planwork_entries[0],
};
