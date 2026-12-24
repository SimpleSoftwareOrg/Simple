#include <stddef.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_agent_word_fields[] = {
    {.name = "word", .scalar = EV_U64, .offset = offsetof(run_agent_word, word), .count = 1},
};

static const ev_field run_agent_read_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_agent_read, run_id), .count = 1},
    {.name = "index", .scalar = EV_U32, .offset = offsetof(run_agent_read, index), .count = 1},
    {.name = "records", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = offsetof(run_agent_read, records), .count = 1,
     .bounded = true, .low = 1, .high = RUN_AGENT_SCAN_WORDS},
    {.name = "layout", .scalar = EV_U32, .offset = offsetof(run_agent_read, layout), .count = 1, .bounded = true,
     .low = RUN_AGENT_SCAN_LAYOUT, .high = RUN_AGENT_SCAN_LAYOUT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_agent_read, reserved),
     .count = RUN_AGENT_READ_RESERVED},
    {.name = "tally.tokens", .scalar = EV_U64, .offset = offsetof(run_agent_read, tally.tokens), .count = RUN_AGENT_TOKEN_KINDS},
    {.name = "tally.cost_micro", .scalar = EV_U64, .offset = offsetof(run_agent_read, tally.cost_micro), .count = 1},
    {.name = "tally.lines", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.lines), .count = 1},
    {.name = "tally.steps", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.steps), .count = 1},
    {.name = "tally.tools", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.tools), .count = 1},
    {.name = "tally.tool_errors", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.tool_errors), .count = 1},
    {.name = "tally.texts", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.texts), .count = 1},
    {.name = "tally.usages", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.usages), .count = 1},
    {.name = "tally.errors", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.errors), .count = 1},
    {.name = "tally.unknown", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.unknown), .count = 1},
    {.name = "tally.malformed", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.malformed), .count = 1},
    {.name = "tally.unlisted", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.unlisted), .count = 1},
    {.name = "tally.chunks", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.chunks), .count = 1},
    {.name = "tally.missing", .scalar = EV_U32, .offset = offsetof(run_agent_read, tally.missing), .count = 1},
    {.name = "tally.first_error", .scalar = EV_U8, .offset = offsetof(run_agent_read, tally.first_error), .count = 1,
     .bounded = true, .low = 0, .high = RUN_AGENT_LAST_ERROR},
    {.name = "tally.has_cost", .scalar = EV_U8, .offset = offsetof(run_agent_read, tally.has_cost), .count = 1,
     .bounded = true, .low = 0, .high = RUN_AGENT_COST_SEEN},
    {.name = "tally.spare", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_agent_read, tally.spare),
     .count = RUN_AGENT_TALLY_SPARE},
};

static const ev_field run_agent_step_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_agent_step, run_id), .count = 1},
    {.name = "step", .scalar = EV_U32, .offset = offsetof(run_agent_step, step), .count = 1},
    {.name = "chunk", .scalar = EV_U32, .offset = offsetof(run_agent_step, chunk), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(run_agent_step, offset), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(run_agent_step, reserved), .count = 1},
};

static const ev_field run_agent_tool_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_agent_tool, run_id), .count = 1},
    {.name = "step", .scalar = EV_U32, .offset = offsetof(run_agent_tool, step), .count = 1},
    {.name = "chunk", .scalar = EV_U32, .offset = offsetof(run_agent_tool, chunk), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(run_agent_tool, offset), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(run_agent_tool, state), .count = 1, .bounded = true, .low = 0,
     .high = RUN_AGENT_LAST_STATE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_agent_tool, reserved),
     .count = RUN_AGENT_TOOL_RESERVED},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(run_agent_tool, name), .count = RUN_AGENT_NAME_BYTES},
};

static const ev_field run_agent_usage_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_agent_usage, run_id), .count = 1},
    {.name = "step", .scalar = EV_U32, .offset = offsetof(run_agent_usage, step), .count = 1},
    {.name = "has_cost", .scalar = EV_U8, .offset = offsetof(run_agent_usage, has_cost), .count = 1, .bounded = true,
     .low = 0, .high = RUN_AGENT_COST_SEEN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_agent_usage, reserved),
     .count = RUN_AGENT_USAGE_RESERVED},
    {.name = "tokens", .scalar = EV_U64, .offset = offsetof(run_agent_usage, tokens), .count = RUN_AGENT_TOKEN_KINDS},
    {.name = "cost_micro", .scalar = EV_U64, .offset = offsetof(run_agent_usage, cost_micro), .count = 1},
};

static const ev_field run_agent_ended_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_agent_ended, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_agent_ended, task_id), .count = 1},
    {.name = "exit_code", .scalar = EV_I32, .offset = offsetof(run_agent_ended, exit_code), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(run_agent_ended, outcome), .count = 1, .bounded = true,
     .low = RUN_AGENT_SUCCESS, .high = RUN_AGENT_CRASHED},
    {.name = "cause", .scalar = EV_U8, .offset = offsetof(run_agent_ended, cause), .count = 1, .bounded = true,
     .low = RUN_AGENT_CAUSE_NONE, .high = RUN_AGENT_CAUSE_NO_ANSWER},
    {.name = "signal", .scalar = EV_U8, .offset = offsetof(run_agent_ended, signal), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_agent_ended, reserved),
     .count = RUN_AGENT_ENDED_RESERVED},
    {.name = "tally.tokens", .scalar = EV_U64, .offset = offsetof(run_agent_ended, tally.tokens), .count = RUN_AGENT_TOKEN_KINDS},
    {.name = "tally.cost_micro", .scalar = EV_U64, .offset = offsetof(run_agent_ended, tally.cost_micro), .count = 1},
    {.name = "tally.lines", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.lines), .count = 1},
    {.name = "tally.steps", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.steps), .count = 1},
    {.name = "tally.tools", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.tools), .count = 1},
    {.name = "tally.tool_errors", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.tool_errors), .count = 1},
    {.name = "tally.texts", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.texts), .count = 1},
    {.name = "tally.usages", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.usages), .count = 1},
    {.name = "tally.errors", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.errors), .count = 1},
    {.name = "tally.unknown", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.unknown), .count = 1},
    {.name = "tally.malformed", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.malformed), .count = 1},
    {.name = "tally.unlisted", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.unlisted), .count = 1},
    {.name = "tally.chunks", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.chunks), .count = 1},
    {.name = "tally.missing", .scalar = EV_U32, .offset = offsetof(run_agent_ended, tally.missing), .count = 1},
    {.name = "tally.first_error", .scalar = EV_U8, .offset = offsetof(run_agent_ended, tally.first_error), .count = 1,
     .bounded = true, .low = 0, .high = RUN_AGENT_LAST_ERROR},
    {.name = "tally.has_cost", .scalar = EV_U8, .offset = offsetof(run_agent_ended, tally.has_cost), .count = 1,
     .bounded = true, .low = 0, .high = RUN_AGENT_COST_SEEN},
    {.name = "tally.spare", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_agent_ended, tally.spare),
     .count = RUN_AGENT_TALLY_SPARE},
};

const ev_entry run_agent_read_entry = {
    .name = "run.agent.read", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_agent_read),
    .fields = run_agent_read_fields, .field_count = sizeof run_agent_read_fields / sizeof run_agent_read_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = RUN_AGENT_SCAN_WORDS * sizeof(run_agent_word),
    .tail_record_bytes = sizeof(run_agent_word), .tail_fields = run_agent_word_fields,
    .tail_field_count = sizeof run_agent_word_fields / sizeof run_agent_word_fields[0]};

const ev_entry run_agent_step_entry = {
    .name = "run.agent.step", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(run_agent_step),
    .fields = run_agent_step_fields, .field_count = sizeof run_agent_step_fields / sizeof run_agent_step_fields[0]};

const ev_entry run_agent_tool_entry = {
    .name = "run.agent.tool", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(run_agent_tool),
    .fields = run_agent_tool_fields, .field_count = sizeof run_agent_tool_fields / sizeof run_agent_tool_fields[0]};

const ev_entry run_agent_usage_entry = {
    .name = "run.agent.usage", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(run_agent_usage),
    .fields = run_agent_usage_fields, .field_count = sizeof run_agent_usage_fields / sizeof run_agent_usage_fields[0]};

const ev_entry run_agent_ended_entry = {
    .name = "run.agent.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_agent_ended),
    .fields = run_agent_ended_fields, .field_count = sizeof run_agent_ended_fields / sizeof run_agent_ended_fields[0]};
