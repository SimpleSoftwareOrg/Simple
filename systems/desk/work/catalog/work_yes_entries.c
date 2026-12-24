#include "systems/desk/work/catalog/work_catalog.h"

static const ev_field work_run_yes_set_fields[] = {
    {.name = "plan_hash", .scalar = EV_U8, .offset = offsetof(work_run_yes_set, plan_hash), .count = WORK_HASH_BYTES},
    {.name = "site_hash", .scalar = EV_U8, .offset = offsetof(work_run_yes_set, site_hash), .count = WORK_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(work_run_yes_set, text_hash), .count = WORK_HASH_BYTES},
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_run_yes_set, site_key), .count = WORK_HASH_BYTES},
    {.name = "given_time_us", .scalar = EV_I64, .offset = offsetof(work_run_yes_set, given_time_us), .count = 1},
    {.name = "end_time_us", .scalar = EV_I64, .offset = offsetof(work_run_yes_set, end_time_us), .count = 1},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(work_run_yes_set, person_id), .count = 1},
    {.name = "given", .scalar = EV_U8, .offset = offsetof(work_run_yes_set, given), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(work_run_yes_set, sender), .count = 1,
     .bounded = true, .low = WORK_SENT_BY_HOST, .high = WORK_SENT_BY_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_run_yes_set, reserved), .count = 2},
};

static const ev_field work_yes_wanted_fields[] = {
    {.name = "plan_hash", .scalar = EV_U8, .offset = offsetof(work_yes_wanted, plan_hash), .count = WORK_HASH_BYTES},
    {.name = "site_hash", .scalar = EV_U8, .offset = offsetof(work_yes_wanted, site_hash), .count = WORK_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(work_yes_wanted, text_hash), .count = WORK_HASH_BYTES},
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_yes_wanted, request_num), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_yes_wanted, run_id), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_yes_wanted, site_id), .count = 1},
    {.name = "before", .scalar = EV_U8, .offset = offsetof(work_yes_wanted, before), .count = 1,
     .bounded = true, .low = WORK_YES_BEFORE_OPEN, .high = WORK_YES_BEFORE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_yes_wanted, reserved), .count = 1},
};

static const ev_field work_yes_answered_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_yes_answered, request_num), .count = 1},
    {.name = "asked_time_us", .scalar = EV_I64, .offset = offsetof(work_yes_answered, asked_time_us), .count = 1},
    {.name = "end_time_us", .scalar = EV_I64, .offset = offsetof(work_yes_answered, end_time_us), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_yes_answered, run_id), .count = 1},
    {.name = "waited_s", .scalar = EV_U32, .offset = offsetof(work_yes_answered, waited_s), .count = 1},
    {.name = "before", .scalar = EV_U8, .offset = offsetof(work_yes_answered, before), .count = 1,
     .bounded = true, .low = WORK_YES_BEFORE_OPEN, .high = WORK_YES_BEFORE_MAX},
    {.name = "yes", .scalar = EV_U8, .offset = offsetof(work_yes_answered, yes), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(work_yes_answered, why), .count = 1,
     .bounded = true, .low = WORK_YES_WHY_NONE, .high = WORK_YES_WHY_MAX},
    {.name = "code", .scalar = EV_U8, .offset = offsetof(work_yes_answered, code), .count = 1,
     .bounded = true, .low = 0, .high = WORK_YES_CODE_MAX},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(work_yes_answered, sender), .count = 1,
     .bounded = true, .low = 0, .high = WORK_SENT_BY_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_yes_answered, reserved), .count = 3},
};

static const ev_field work_club_way_set_fields[] = {
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(work_club_way_set, person_id), .count = 1},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(work_club_way_set, way), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_way_set, reserved), .count = 3},
};

static const ev_field work_club_terms_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_club_terms, job_id), .count = WORK_JOB_ID_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(work_club_terms, text_hash), .count = WORK_HASH_BYTES},
    {.name = "account_hash", .scalar = EV_U8, .offset = offsetof(work_club_terms, account_hash), .count = WORK_HASH_BYTES},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_club_terms, lease_seq), .count = 1},
};

const ev_entry work_run_yes_set_entry = {
    .name = "work.run_yes_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_run_yes_set), .fields = work_run_yes_set_fields,
    .field_count = sizeof work_run_yes_set_fields / sizeof work_run_yes_set_fields[0]};

const ev_entry work_yes_wanted_entry = {
    .name = "work.yes_wanted", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_yes_wanted), .fields = work_yes_wanted_fields,
    .field_count = sizeof work_yes_wanted_fields / sizeof work_yes_wanted_fields[0]};

const ev_entry work_yes_answered_entry = {
    .name = "work.yes_answered", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_yes_answered), .fields = work_yes_answered_fields,
    .field_count = sizeof work_yes_answered_fields / sizeof work_yes_answered_fields[0]};

const ev_entry work_club_way_set_entry = {
    .name = "work.club_way_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_club_way_set), .fields = work_club_way_set_fields,
    .field_count = sizeof work_club_way_set_fields / sizeof work_club_way_set_fields[0]};

const ev_entry work_club_terms_entry = {
    .name = "work.club_terms", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_club_terms), .fields = work_club_terms_fields,
    .field_count = sizeof work_club_terms_fields / sizeof work_club_terms_fields[0]};

const ev_entry work_club_question_entry = {
    .name = "work.club_question", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_yes_wanted), .fields = work_yes_wanted_fields,
    .field_count = sizeof work_yes_wanted_fields / sizeof work_yes_wanted_fields[0]};

const ev_entry work_club_answer_entry = {
    .name = "work.club_answer", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_yes_answered), .fields = work_yes_answered_fields,
    .field_count = sizeof work_yes_answered_fields / sizeof work_yes_answered_fields[0]};
