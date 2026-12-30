#include "systems/factory_crew/work/catalog/crew_cost_records.h"
#include "systems/factory_crew/work/catalog/crew_seat_records.h"

static const ev_field crew_seat_cost_fields[] = {
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, item), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, goal), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "fresh_tokens", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, fresh_tokens), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "cache_read_tokens", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, cache_read_tokens), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "cache_write_short_tokens", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, cache_write_short_tokens), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "cache_write_long_tokens", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, cache_write_long_tokens), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "out_tokens", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, out_tokens), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "list_price", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, list_price), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "money_paid", .scalar = EV_U64, .offset = offsetof(crew_seat_cost, money_paid), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "share_ppm", .scalar = EV_U32, .offset = offsetof(crew_seat_cost, share_ppm), .count = 1},
    {.name = "known", .scalar = EV_U8, .offset = offsetof(crew_seat_cost, known), .count = 1,
     .bounded = true, .low = 0, .high = CREW_COST_KNOWN_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_seat_cost, reserved), .count = 3},
};

static const ev_field crew_goal_priced_fields[] = {
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_goal_priced, goal), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_goal_priced, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "price_ppm", .scalar = EV_U32, .offset = offsetof(crew_goal_priced, price_ppm), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_goal_priced, reserved), .count = 4},
};

static const ev_field crew_goal_over_fields[] = {
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_goal_over, goal), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "used_ppm", .scalar = EV_U32, .offset = offsetof(crew_goal_over, used_ppm), .count = 1},
    {.name = "price_ppm", .scalar = EV_U32, .offset = offsetof(crew_goal_over, price_ppm), .count = 1},
};

static const ev_field crew_work_judged_fields[] = {
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_work_judged, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_work_judged, item), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "judging_run", .scalar = EV_U64, .offset = offsetof(crew_work_judged, judging_run), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "findings", .scalar = EV_U16, .offset = offsetof(crew_work_judged, findings), .count = 1},
    {.name = "right", .scalar = EV_U16, .offset = offsetof(crew_work_judged, right), .count = 1},
    {.name = "judge", .scalar = EV_U8, .offset = offsetof(crew_work_judged, judge), .count = 1,
     .bounded = true, .low = CREW_JUDGE_CHECKS, .high = CREW_JUDGE_PERSON},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(crew_work_judged, result), .count = 1,
     .bounded = true, .low = CREW_PASSED, .high = CREW_MISSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_work_judged, reserved), .count = 2},
};

static const ev_field crew_exam_done_fields[] = {
    {.name = "exam_digest", .scalar = EV_U8, .offset = offsetof(crew_exam_done, exam_digest), .count = CREW_DIGEST_BYTES},
    {.name = "tokens", .scalar = EV_U64, .offset = offsetof(crew_exam_done, tokens), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "list_price", .scalar = EV_U64, .offset = offsetof(crew_exam_done, list_price), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "seconds", .scalar = EV_U32, .offset = offsetof(crew_exam_done, seconds), .count = 1},
    {.name = "right", .scalar = EV_U16, .offset = offsetof(crew_exam_done, right), .count = 1},
    {.name = "asked", .scalar = EV_U16, .offset = offsetof(crew_exam_done, asked), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "job", .scalar = EV_U8, .offset = offsetof(crew_exam_done, job), .count = 1,
     .bounded = true, .low = 1, .high = CREW_JOB_MOST},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(crew_exam_done, program), .count = 1,
     .bounded = true, .low = 1, .high = CREW_PROGRAM_MOST},
    {.name = "effort", .scalar = EV_U8, .offset = offsetof(crew_exam_done, effort), .count = 1,
     .bounded = true, .low = CREW_EFFORT_NOT_SET, .high = CREW_EFFORT_MOST},
    {.name = "vendor", .scalar = EV_U8, .offset = offsetof(crew_exam_done, vendor), .count = 1,
     .bounded = true, .low = 1, .high = CREW_VENDOR_MOST},
    {.name = "model_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(crew_exam_done, model_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CREW_MODEL_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_exam_done, reserved), .count = 2},
};

static const ev_field crew_brief_given_fields[] = {
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_brief_given, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "records", .scalar = EV_U64, .offset = offsetof(crew_brief_given, records), .count = CREW_RECORDS_MOST},
    {.name = "bytes", .scalar = EV_U16, .offset = offsetof(crew_brief_given, bytes), .count = 1},
    {.name = "group", .scalar = EV_U8, .offset = offsetof(crew_brief_given, group), .count = 1,
     .bounded = true, .low = CREW_GROUP_GETS, .high = CREW_GROUP_CONTROL},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(crew_brief_given, count), .count = 1,
     .bounded = true, .low = 0, .high = CREW_RECORDS_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_brief_given, reserved), .count = 4},
};

const ev_entry crew_seat_cost_entry = {
    .name = "work.seat_cost", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_seat_cost),
    .fields = crew_seat_cost_fields, .field_count = sizeof crew_seat_cost_fields / sizeof crew_seat_cost_fields[0]};

const ev_entry crew_goal_priced_entry = {
    .name = "work.goal_priced", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_goal_priced),
    .fields = crew_goal_priced_fields, .field_count = sizeof crew_goal_priced_fields / sizeof crew_goal_priced_fields[0]};

const ev_entry crew_goal_over_entry = {
    .name = "work.goal_over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_goal_over),
    .fields = crew_goal_over_fields, .field_count = sizeof crew_goal_over_fields / sizeof crew_goal_over_fields[0]};

const ev_entry crew_work_judged_entry = {
    .name = "work.judged", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_work_judged),
    .fields = crew_work_judged_fields, .field_count = sizeof crew_work_judged_fields / sizeof crew_work_judged_fields[0]};

const ev_entry crew_exam_done_entry = {
    .name = "work.exam_done", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_exam_done),
    .fields = crew_exam_done_fields, .field_count = sizeof crew_exam_done_fields / sizeof crew_exam_done_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CREW_MODEL_MOST};

const ev_entry crew_brief_given_entry = {
    .name = "work.brief_given", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_brief_given),
    .fields = crew_brief_given_fields, .field_count = sizeof crew_brief_given_fields / sizeof crew_brief_given_fields[0]};
