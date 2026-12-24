#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_AGENT_RECORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_AGENT_RECORDS_H

#include <stddef.h>
#include <stdint.h>

enum {
    RUN_AGENT_READ_BYTES = 128,
    RUN_AGENT_STEP_BYTES = 24,
    RUN_AGENT_TOOL_BYTES = 64,
    RUN_AGENT_USAGE_BYTES = 64,
    RUN_AGENT_ENDED_BYTES = 128,
    RUN_AGENT_TALLY_BYTES = 104,
    RUN_AGENT_TALLY_AT = 24,
    RUN_AGENT_TOKEN_KINDS = 5,
    RUN_AGENT_TOKEN_CACHED = 3,
    RUN_AGENT_NAME_BYTES = 40,
    RUN_AGENT_SCAN_WORDS = 28,
    RUN_AGENT_SCAN_LAYOUT = 1,
    RUN_AGENT_COST_SEEN = 1,
    RUN_AGENT_LAST_STATE = 3,
    RUN_AGENT_LAST_ERROR = 4,
    RUN_AGENT_TALLY_SPARE = 6,
    RUN_AGENT_READ_RESERVED = 4,
    RUN_AGENT_TOOL_RESERVED = 3,
    RUN_AGENT_USAGE_RESERVED = 3,
    RUN_AGENT_ENDED_RESERVED = 1
};

enum { RUN_AGENT_SUCCESS = 1, RUN_AGENT_FAILED = 2, RUN_AGENT_TIMEOUT = 3, RUN_AGENT_QUOTA = 4, RUN_AGENT_CRASHED = 5 };

enum {
    RUN_AGENT_CAUSE_NONE = 0,
    RUN_AGENT_CAUSE_WALL = 1,
    RUN_AGENT_CAUSE_STOPPED = 2,
    RUN_AGENT_CAUSE_KILLED = 3,
    RUN_AGENT_CAUSE_LOST = 4,
    RUN_AGENT_CAUSE_REFUSED = 5,
    RUN_AGENT_CAUSE_AUTH = 6,
    RUN_AGENT_CAUSE_QUOTA = 7,
    RUN_AGENT_CAUSE_PROVIDER = 8,
    RUN_AGENT_CAUSE_ERROR = 9,
    RUN_AGENT_CAUSE_SIGNAL = 10,
    RUN_AGENT_CAUSE_EXIT = 11,
    RUN_AGENT_CAUSE_EMPTY = 12,
    RUN_AGENT_CAUSE_SILENT = 13,
    RUN_AGENT_CAUSE_NO_ANSWER = 14
};

typedef struct run_agent_tally {
    uint64_t tokens[RUN_AGENT_TOKEN_KINDS];
    uint64_t cost_micro;
    uint32_t lines;
    uint32_t steps;
    uint32_t tools;
    uint32_t tool_errors;
    uint32_t texts;
    uint32_t usages;
    uint32_t errors;
    uint32_t unknown;
    uint32_t malformed;
    uint32_t unlisted;
    uint32_t chunks;
    uint32_t missing;
    uint8_t first_error;
    uint8_t has_cost;
    uint8_t spare[RUN_AGENT_TALLY_SPARE];
} run_agent_tally;

typedef struct run_agent_read {
    uint64_t run_id;
    uint32_t index;
    uint32_t records;
    uint32_t layout;
    uint8_t reserved[RUN_AGENT_READ_RESERVED];
    run_agent_tally tally;
} run_agent_read;

typedef struct run_agent_word {
    uint64_t word;
} run_agent_word;

typedef struct run_agent_step {
    uint64_t run_id;
    uint32_t step;
    uint32_t chunk;
    uint32_t offset;
    uint32_t reserved;
} run_agent_step;

typedef struct run_agent_tool {
    uint64_t run_id;
    uint32_t step;
    uint32_t chunk;
    uint32_t offset;
    uint8_t state;
    uint8_t reserved[RUN_AGENT_TOOL_RESERVED];
    char name[RUN_AGENT_NAME_BYTES];
} run_agent_tool;

typedef struct run_agent_usage {
    uint64_t run_id;
    uint32_t step;
    uint8_t has_cost;
    uint8_t reserved[RUN_AGENT_USAGE_RESERVED];
    uint64_t tokens[RUN_AGENT_TOKEN_KINDS];
    uint64_t cost_micro;
} run_agent_usage;

typedef struct run_agent_ended {
    uint64_t run_id;
    uint64_t task_id;
    int32_t exit_code;
    uint8_t outcome;
    uint8_t cause;
    uint8_t signal;
    uint8_t reserved[RUN_AGENT_ENDED_RESERVED];
    run_agent_tally tally;
} run_agent_ended;

_Static_assert(sizeof(run_agent_tally) == RUN_AGENT_TALLY_BYTES, "the agent tally is 104 bytes");
_Static_assert(sizeof(run_agent_read) == RUN_AGENT_READ_BYTES, "run.agent.read is 128 bytes");
_Static_assert(offsetof(run_agent_read, tally) == RUN_AGENT_TALLY_AT, "run.agent.read.tally at 24");
_Static_assert(sizeof(run_agent_step) == RUN_AGENT_STEP_BYTES, "run.agent.step is 24 bytes");
_Static_assert(sizeof(run_agent_tool) == RUN_AGENT_TOOL_BYTES, "run.agent.tool is 64 bytes");
_Static_assert(sizeof(run_agent_usage) == RUN_AGENT_USAGE_BYTES, "run.agent.usage is 64 bytes");
_Static_assert(sizeof(run_agent_ended) == RUN_AGENT_ENDED_BYTES, "run.agent.ended is 128 bytes");
_Static_assert(offsetof(run_agent_ended, tally) == RUN_AGENT_TALLY_AT, "run.agent.ended.tally at 24");

#endif
