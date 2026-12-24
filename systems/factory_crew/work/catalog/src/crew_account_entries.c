#include "systems/factory_crew/work/catalog/crew_account_records.h"

static const ev_field crew_asked_fields[] = {
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(crew_asked, answer_to), .count = 1},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_asked, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "about", .scalar = EV_U64, .offset = offsetof(crew_asked, about), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "second", .scalar = EV_U64, .offset = offsetof(crew_asked, second), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "value", .scalar = EV_U64, .offset = offsetof(crew_asked, value), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(crew_asked, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(crew_asked, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CREW_TEXT_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(crew_asked, what), .count = 1,
     .bounded = true, .low = CREW_ASK_ACCOUNT, .high = CREW_ASK_BILL},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(crew_asked, caller), .count = 1,
     .bounded = true, .low = CREW_CALLER_PERSON, .high = CREW_CALLER_PROGRAM},
    {.name = "text_seal", .scalar = EV_U8, .offset = offsetof(crew_asked, text_seal), .count = 1,
     .bounded = true, .low = CREW_PLAIN_TEXT, .high = CREW_SEAL_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_asked, reserved), .count = 3},
};

static const ev_field crew_answered_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(crew_answered, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "made", .scalar = EV_U64, .offset = offsetof(crew_answered, made), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(crew_answered, result), .count = 1,
     .bounded = true, .low = CREW_DONE, .high = CREW_WITHDRAWN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_answered, reserved), .count = 7},
};

static const ev_field crew_account_added_fields[] = {
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_account_added, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_account_added, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "login", .scalar = EV_U64, .offset = offsetof(crew_account_added, login), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "login_version", .scalar = EV_U32, .offset = offsetof(crew_account_added, login_version), .count = 1},
    {.name = "goal_milli", .scalar = EV_U16, .offset = offsetof(crew_account_added, goal_milli), .count = 1,
     .bounded = true, .low = 0, .high = CREW_WHOLE_MILLI},
    {.name = "reserve_milli", .scalar = EV_U16, .offset = offsetof(crew_account_added, reserve_milli), .count = 1,
     .bounded = true, .low = 0, .high = CREW_WHOLE_MILLI},
    {.name = "runs_at_once", .scalar = EV_U16, .offset = offsetof(crew_account_added, runs_at_once), .count = 1,
     .bounded = true, .low = 1, .high = CREW_RUNS_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(crew_account_added, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CREW_NAME_HELD_MOST},
    {.name = "vendor", .scalar = EV_U8, .offset = offsetof(crew_account_added, vendor), .count = 1,
     .bounded = true, .low = 1, .high = CREW_VENDOR_MOST},
    {.name = "basis", .scalar = EV_U8, .offset = offsetof(crew_account_added, basis), .count = 1,
     .bounded = true, .low = CREW_BY_PLAN, .high = CREW_BY_KEY},
    {.name = "own_work", .scalar = EV_U8, .offset = offsetof(crew_account_added, own_work), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "name_seal", .scalar = EV_U8, .offset = offsetof(crew_account_added, name_seal), .count = 1,
     .bounded = true, .low = CREW_PLAIN_TEXT, .high = CREW_SEAL_MOST},
};

static const ev_field crew_account_changed_fields[] = {
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_account_changed, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_account_changed, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(crew_account_changed, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "value", .scalar = EV_U32, .offset = offsetof(crew_account_changed, value), .count = 1},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(crew_account_changed, what), .count = 1,
     .bounded = true, .low = CREW_CHANGED_GOAL, .high = CREW_CHANGED_CLOSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_account_changed, reserved), .count = 3},
};

static const ev_field crew_account_lent_fields[] = {
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_account_lent, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "owner", .scalar = EV_U64, .offset = offsetof(crew_account_lent, owner), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_account_lent, person), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_account_lent, goal), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(crew_account_lent, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(crew_account_lent, state), .count = 1,
     .bounded = true, .low = CREW_LENT, .high = CREW_LOAN_OVER},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_account_lent, reserved), .count = 7},
};

static const ev_field crew_account_bound_fields[] = {
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_account_bound, goal), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_account_bound, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_account_bound, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "vendor", .scalar = EV_U8, .offset = offsetof(crew_account_bound, vendor), .count = 1,
     .bounded = true, .low = 1, .high = CREW_VENDOR_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_account_bound, reserved), .count = 7},
};

static const ev_field crew_vendor_rule_fields[] = {
    {.name = "read_us", .scalar = EV_I64, .offset = offsetof(crew_vendor_rule, read_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_vendor_rule, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "page_digest", .scalar = EV_U8, .offset = offsetof(crew_vendor_rule, page_digest), .count = CREW_DIGEST_BYTES},
    {.name = "vendor", .scalar = EV_U8, .offset = offsetof(crew_vendor_rule, vendor), .count = 1,
     .bounded = true, .low = 1, .high = CREW_VENDOR_MOST},
    {.name = "own_program_only", .scalar = EV_U8, .offset = offsetof(crew_vendor_rule, own_program_only), .count = 1,
     .bounded = true, .low = CREW_NOT_KNOWN, .high = CREW_NO},
    {.name = "login_on_server", .scalar = EV_U8, .offset = offsetof(crew_vendor_rule, login_on_server), .count = 1,
     .bounded = true, .low = CREW_NOT_KNOWN, .high = CREW_NO},
    {.name = "account_change", .scalar = EV_U8, .offset = offsetof(crew_vendor_rule, account_change), .count = 1,
     .bounded = true, .low = CREW_NOT_KNOWN, .high = CREW_CHANGE_BY_ITSELF},
    {.name = "public_code", .scalar = EV_U8, .offset = offsetof(crew_vendor_rule, public_code), .count = 1,
     .bounded = true, .low = CREW_NOT_KNOWN, .high = CREW_NO},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_vendor_rule, reserved), .count = 3},
};

const ev_entry crew_asked_entry = {
    .name = "work.crew_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_asked),
    .fields = crew_asked_fields, .field_count = sizeof crew_asked_fields / sizeof crew_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CREW_TEXT_MOST};

const ev_entry crew_answered_entry = {
    .name = "work.crew_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_answered),
    .fields = crew_answered_fields, .field_count = sizeof crew_answered_fields / sizeof crew_answered_fields[0]};

const ev_entry crew_account_added_entry = {
    .name = "work.account_added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_account_added),
    .fields = crew_account_added_fields, .field_count = sizeof crew_account_added_fields / sizeof crew_account_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CREW_NAME_HELD_MOST};

const ev_entry crew_account_changed_entry = {
    .name = "work.account_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_account_changed),
    .fields = crew_account_changed_fields, .field_count = sizeof crew_account_changed_fields / sizeof crew_account_changed_fields[0]};

const ev_entry crew_account_lent_entry = {
    .name = "work.account_lent", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_account_lent),
    .fields = crew_account_lent_fields, .field_count = sizeof crew_account_lent_fields / sizeof crew_account_lent_fields[0]};

const ev_entry crew_account_bound_entry = {
    .name = "work.account_bound", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_account_bound),
    .fields = crew_account_bound_fields, .field_count = sizeof crew_account_bound_fields / sizeof crew_account_bound_fields[0]};

const ev_entry crew_vendor_rule_entry = {
    .name = "work.vendor_rule", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_vendor_rule),
    .fields = crew_vendor_rule_fields, .field_count = sizeof crew_vendor_rule_fields / sizeof crew_vendor_rule_fields[0]};
