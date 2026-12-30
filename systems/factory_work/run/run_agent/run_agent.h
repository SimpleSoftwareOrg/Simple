#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_AGENT_RUN_AGENT_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_AGENT_RUN_AGENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/agent/agent.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum {
    RUN_AGENT_SLOTS = 8,
    RUN_AGENT_MOST_STEPS = 32,
    RUN_AGENT_MOST_TOOLS = 32,
    RUN_AGENT_MOST_USAGES = 32,
    RUN_AGENT_SLOT_BYTES = 360,
    RUN_AGENT_TABLE_BYTES = 2896,
    RUN_AGENT_END_RESERVED = 3
};

enum { RUN_AGENT_SLOT_FREE = 0, RUN_AGENT_SLOT_READING = 1, RUN_AGENT_SLOT_ENDED = 2 };

typedef struct run_agent_slot {
    uint64_t run_id;
    uint64_t task_id;
    uint64_t age;
    uint32_t next_index;
    uint8_t state;
    uint8_t outcome;
    uint8_t cause;
    uint8_t reserved;
    run_agent_tally tally;
    agent_scan scan;
} run_agent_slot;

typedef struct run_agent_table {
    uint64_t claims;
    uint32_t evicted;
    uint32_t reserved;
    run_agent_slot slots[RUN_AGENT_SLOTS];
} run_agent_table;

typedef struct run_agent_end {
    int32_t exit_code;
    uint32_t chunks;
    uint16_t kind;
    uint8_t term_kind;
    uint8_t reason;
    uint8_t signal;
    uint8_t reserved[RUN_AGENT_END_RESERVED];
} run_agent_end;

_Static_assert(sizeof(agent_scan) == RUN_AGENT_SCAN_WORDS * sizeof(run_agent_word), "the scan is the read tail");
_Static_assert(RUN_AGENT_TOKEN_KINDS == AGENT_TOKEN_KINDS, "five token counts");
_Static_assert(RUN_AGENT_TOKEN_CACHED == AGENT_TOKEN_CACHE_READ, "the cached tokens have the same place");
_Static_assert(RUN_AGENT_NAME_BYTES == AGENT_TOOL_BYTES, "a tool name is 40 bytes");
_Static_assert(RUN_AGENT_LAST_ERROR == AGENT_ERROR_OTHER, "four error kinds");
_Static_assert(RUN_AGENT_LAST_STATE == AGENT_TOOL_OTHER, "three tool states");
_Static_assert(sizeof(run_agent_slot) == RUN_AGENT_SLOT_BYTES, "an agent slot is 360 bytes");
_Static_assert(sizeof(run_agent_table) == RUN_AGENT_TABLE_BYTES, "the agent table is 2896 bytes");

typedef struct run_agent_state {
    run_agent_table table;
} run_agent_state;

extern const ev_module run_agent_module;

__attribute__((warn_unused_result)) uint32_t run_agent_index(const run_agent_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_agent_reading(const run_agent_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_agent_room(const run_agent_table *table);
void run_agent_count(run_agent_tally *tally, const agent_line *line);
__attribute__((warn_unused_result)) uint8_t run_agent_cause(const run_agent_end *end, const run_agent_tally *tally);
__attribute__((warn_unused_result)) uint8_t run_agent_outcome(uint8_t cause);

#endif
