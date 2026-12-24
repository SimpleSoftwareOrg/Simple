#include "systems/factory_crew/work/catalog/crew_seat_records.h"

static const ev_field crew_role_set_fields[] = {
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_role_set, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "exam", .scalar = EV_U64, .offset = offsetof(crew_role_set, exam), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "job", .scalar = EV_U8, .offset = offsetof(crew_role_set, job), .count = 1,
     .bounded = true, .low = 1, .high = CREW_JOB_MOST},
    {.name = "work_class", .scalar = EV_U8, .offset = offsetof(crew_role_set, work_class), .count = 1,
     .bounded = true, .low = CREW_PLAIN, .high = CREW_HARD},
    {.name = "rung", .scalar = EV_U8, .offset = offsetof(crew_role_set, rung), .count = 1,
     .bounded = true, .low = 0, .high = CREW_RUNG_MOST},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(crew_role_set, program), .count = 1,
     .bounded = true, .low = 1, .high = CREW_PROGRAM_MOST},
    {.name = "effort", .scalar = EV_U8, .offset = offsetof(crew_role_set, effort), .count = 1,
     .bounded = true, .low = CREW_EFFORT_NOT_SET, .high = CREW_EFFORT_MOST},
    {.name = "vendor", .scalar = EV_U8, .offset = offsetof(crew_role_set, vendor), .count = 1,
     .bounded = true, .low = 1, .high = CREW_VENDOR_MOST},
    {.name = "model_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(crew_role_set, model_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CREW_MODEL_MOST},
};

static const ev_field crew_seat_asked_fields[] = {
    {.name = "step.seq", .scalar = EV_U64, .offset = offsetof(crew_seat_asked, step.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "step.cluster", .scalar = EV_U32, .offset = offsetof(crew_seat_asked, step.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "step.epoch", .scalar = EV_U32, .offset = offsetof(crew_seat_asked, step.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_seat_asked, item), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_seat_asked, goal), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_seat_asked, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run_before", .scalar = EV_U64, .offset = offsetof(crew_seat_asked, run_before), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "tokens_left", .scalar = EV_U64, .offset = offsetof(crew_seat_asked, tokens_left), .count = 1},
    {.name = "minutes_left", .scalar = EV_U32, .offset = offsetof(crew_seat_asked, minutes_left), .count = 1},
    {.name = "job", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, job), .count = 1,
     .bounded = true, .low = 1, .high = CREW_JOB_MOST},
    {.name = "work_class", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, work_class), .count = 1,
     .bounded = true, .low = CREW_PLAIN, .high = CREW_HARD},
    {.name = "is_public", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, is_public), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "faults", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, faults), .count = 1,
     .bounded = true, .low = 0, .high = CREW_FAULTS_MOST},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, level), .count = 1,
     .bounded = true, .low = CREW_NOW, .high = CREW_LATER},
    {.name = "worst_origin", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, worst_origin), .count = 1,
     .bounded = true, .low = CREW_FROM_OWNER, .high = CREW_FROM_FOREIGN},
    {.name = "own_work", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, own_work), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "place", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, place), .count = 1,
     .bounded = true, .low = 0, .high = CREW_PLACE_MOST},
    {.name = "marks", .scalar = EV_U8, .offset = offsetof(crew_seat_asked, marks), .count = 1,
     .bounded = true, .low = 0, .high = CREW_MARK_ANOTHER_MODEL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_seat_asked, reserved), .count = 3},
};

static const ev_field crew_seat_given_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(crew_seat_given, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_seat_given, item), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_seat_given, goal), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_seat_given, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_seat_given, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "goes_on", .scalar = EV_U64, .offset = offsetof(crew_seat_given, goes_on), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "purse", .scalar = EV_U64, .offset = offsetof(crew_seat_given, purse), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "reserved_amount", .scalar = EV_U64, .offset = offsetof(crew_seat_given, reserved_amount), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "expected_ppm", .scalar = EV_U32, .offset = offsetof(crew_seat_given, expected_ppm), .count = 1},
    {.name = "model_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(crew_seat_given, model_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CREW_MODEL_MOST},
    {.name = "job", .scalar = EV_U8, .offset = offsetof(crew_seat_given, job), .count = 1,
     .bounded = true, .low = 1, .high = CREW_JOB_MOST},
    {.name = "work_class", .scalar = EV_U8, .offset = offsetof(crew_seat_given, work_class), .count = 1,
     .bounded = true, .low = CREW_PLAIN, .high = CREW_HARD},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(crew_seat_given, program), .count = 1,
     .bounded = true, .low = 1, .high = CREW_PROGRAM_MOST},
    {.name = "rung", .scalar = EV_U8, .offset = offsetof(crew_seat_given, rung), .count = 1,
     .bounded = true, .low = 0, .high = CREW_RUNG_MOST},
    {.name = "effort", .scalar = EV_U8, .offset = offsetof(crew_seat_given, effort), .count = 1,
     .bounded = true, .low = CREW_EFFORT_NOT_SET, .high = CREW_EFFORT_MOST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(crew_seat_given, reason), .count = 1,
     .bounded = true, .low = CREW_GIVEN_FIRST, .high = CREW_GIVEN_WARM},
    {.name = "own_work", .scalar = EV_U8, .offset = offsetof(crew_seat_given, own_work), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_seat_given, reserved), .count = 3},
};

static const ev_field crew_seat_waits_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(crew_seat_waits, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_seat_waits, account), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(crew_seat_waits, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(crew_seat_waits, reason), .count = 1,
     .bounded = true, .low = CREW_WAITS_LIMIT, .high = CREW_WAITS_LIST_FULL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_seat_waits, reserved), .count = 7},
};

static const ev_field crew_seat_still_fields[] = {
    {.name = "step.seq", .scalar = EV_U64, .offset = offsetof(crew_seat_still, step.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "step.cluster", .scalar = EV_U32, .offset = offsetof(crew_seat_still, step.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "step.epoch", .scalar = EV_U32, .offset = offsetof(crew_seat_still, step.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(crew_seat_still, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(crew_seat_still, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(crew_seat_still, state), .count = 1,
     .bounded = true, .low = CREW_STILL_WAITS, .high = CREW_STILL_RESTS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_seat_still, reserved), .count = 7},
};

static const ev_field crew_seat_ended_fields[] = {
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_seat_ended, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(crew_seat_ended, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_seat_ended, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "resets_us", .scalar = EV_I64, .offset = offsetof(crew_seat_ended, resets_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "tokens", .scalar = EV_U64, .offset = offsetof(crew_seat_ended, tokens), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "seconds", .scalar = EV_U32, .offset = offsetof(crew_seat_ended, seconds), .count = 1},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(crew_seat_ended, verdict), .count = 1,
     .bounded = true, .low = CREW_ENDED_DONE, .high = CREW_ENDED_WITHDRAWN},
    {.name = "item_end", .scalar = EV_U8, .offset = offsetof(crew_seat_ended, item_end), .count = 1,
     .bounded = true, .low = CREW_ITEM_DONE, .high = CREW_ITEM_LIMIT},
    {.name = "worst_origin", .scalar = EV_U8, .offset = offsetof(crew_seat_ended, worst_origin), .count = 1,
     .bounded = true, .low = CREW_FROM_OWNER, .high = CREW_FROM_FOREIGN},
    {.name = "resting", .scalar = EV_U8, .offset = offsetof(crew_seat_ended, resting), .count = 1,
     .bounded = true, .low = 0, .high = 1},
};

const ev_entry crew_role_set_entry = {
    .name = "work.role_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_role_set),
    .fields = crew_role_set_fields, .field_count = sizeof crew_role_set_fields / sizeof crew_role_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CREW_MODEL_MOST};

const ev_entry crew_seat_asked_entry = {
    .name = "work.seat_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_seat_asked),
    .fields = crew_seat_asked_fields, .field_count = sizeof crew_seat_asked_fields / sizeof crew_seat_asked_fields[0]};

const ev_entry crew_seat_given_entry = {
    .name = "work.seat_given", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_seat_given),
    .fields = crew_seat_given_fields, .field_count = sizeof crew_seat_given_fields / sizeof crew_seat_given_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CREW_MODEL_MOST};

const ev_entry crew_seat_waits_entry = {
    .name = "work.seat_waits", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_seat_waits),
    .fields = crew_seat_waits_fields, .field_count = sizeof crew_seat_waits_fields / sizeof crew_seat_waits_fields[0]};

const ev_entry crew_seat_still_entry = {
    .name = "work.seat_still", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_seat_still),
    .fields = crew_seat_still_fields, .field_count = sizeof crew_seat_still_fields / sizeof crew_seat_still_fields[0]};

const ev_entry crew_seat_ended_entry = {
    .name = "work.seat_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_seat_ended),
    .fields = crew_seat_ended_fields, .field_count = sizeof crew_seat_ended_fields / sizeof crew_seat_ended_fields[0]};
