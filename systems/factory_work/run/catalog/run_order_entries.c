#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_limit_fields[] = {
    {.name = "runs", .scalar = EV_U8, .offset = offsetof(run_limit, runs), .count = 1, .bounded = true,
     .low = RUN_RUNS_DEFAULT, .high = RUN_RUNS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_limit, reserved),
     .count = RUN_LIMIT_RESERVED},
};

static const ev_field run_asked_fields[] = {
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(run_asked, call_seq), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_asked, run_id), .count = 1},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_asked, issue), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_asked, wall_limit_ms), .count = 1,
     .bounded = true, .low = 0, .high = RUN_ASKED_WALL_MAX_MS},
    {.name = "verb", .scalar = EV_U8, .offset = offsetof(run_asked, verb), .count = 1, .bounded = true,
     .low = RUN_VERB_START, .high = RUN_VERB_ISSUES},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(run_asked, source), .count = 1, .bounded = true,
     .low = RUN_SOURCE_SCREEN, .high = RUN_SOURCE_TOOL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_asked, reserved),
     .count = RUN_ASKED_RESERVED},
};

static const ev_field run_answered_fields[] = {
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(run_answered, call_seq), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_answered, run_id), .count = 1},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_answered, issue), .count = 1},
    {.name = "verb", .scalar = EV_U8, .offset = offsetof(run_answered, verb), .count = 1, .bounded = true,
     .low = RUN_VERB_START, .high = RUN_VERB_ISSUES},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(run_answered, source), .count = 1, .bounded = true,
     .low = RUN_SOURCE_SCREEN, .high = RUN_SOURCE_TOOL},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(run_answered, answer), .count = 1, .bounded = true,
     .low = RUN_ANSWER_TAKEN, .high = RUN_ANSWER_BAD_LIMIT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_answered, reserved),
     .count = 1},
};

static const ev_field run_discard_wanted_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_discard_wanted, run_id), .count = 1},
};

static const ev_field run_discarded_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_discarded, run_id), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_discarded, reason), .count = 1, .bounded = true,
     .low = 0, .high = RUN_WHY_STORE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_discarded, reserved),
     .count = RUN_DISCARDED_RESERVED},
};

static const ev_field run_issues_wanted_fields[] = {
    {.name = "ask_seq", .scalar = EV_U64, .offset = offsetof(run_issues_wanted, ask_seq), .count = 1},
};

static const ev_field run_issues_listed_fields[] = {
    {.name = "count", .scalar = EV_U32, .offset = offsetof(run_issues_listed, count), .count = 1},
    {.name = "text_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(run_issues_listed, text_bytes),
     .count = 1, .bounded = true, .low = 0, .high = RUN_ISSUES_TEXT_MAX},
};

static const ev_field run_issues_failed_fields[] = {
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_issues_failed, reason), .count = 1, .bounded = true,
     .low = RUN_WHY_BAD, .high = RUN_WHY_STORE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_issues_failed, reserved),
     .count = RUN_ISSUES_FAILED_RESERVED},
};

const ev_entry run_asked_entry = {
    .name = "run.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_asked),
    .fields = run_asked_fields,
    .field_count = sizeof run_asked_fields / sizeof run_asked_fields[0]};

const ev_entry run_answered_entry = {
    .name = "run.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_answered),
    .fields = run_answered_fields,
    .field_count = sizeof run_answered_fields / sizeof run_answered_fields[0]};

const ev_entry run_discard_wanted_entry = {
    .name = "run.discard.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_discard_wanted),
    .fields = run_discard_wanted_fields,
    .field_count = sizeof run_discard_wanted_fields / sizeof run_discard_wanted_fields[0]};

const ev_entry run_discarded_entry = {
    .name = "run.discarded", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_discarded),
    .fields = run_discarded_fields,
    .field_count = sizeof run_discarded_fields / sizeof run_discarded_fields[0]};

const ev_entry run_issues_wanted_entry = {
    .name = "run.issues.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_issues_wanted),
    .fields = run_issues_wanted_fields,
    .field_count = sizeof run_issues_wanted_fields / sizeof run_issues_wanted_fields[0]};

const ev_entry run_issues_listed_entry = {
    .name = "run.issues.listed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_issues_listed),
    .fields = run_issues_listed_fields,
    .field_count = sizeof run_issues_listed_fields / sizeof run_issues_listed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_ISSUES_TEXT_MAX};

const ev_entry run_issues_failed_entry = {
    .name = "run.issues.failed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_issues_failed),
    .fields = run_issues_failed_fields,
    .field_count = sizeof run_issues_failed_fields / sizeof run_issues_failed_fields[0]};

const ev_entry run_limit_entry = {
    .name = "run.limit", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_limit),
    .fields = run_limit_fields, .field_count = sizeof run_limit_fields / sizeof run_limit_fields[0]};
