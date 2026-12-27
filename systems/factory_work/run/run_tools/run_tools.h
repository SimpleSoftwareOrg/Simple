#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_RUN_TOOLS_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_RUN_TOOLS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "lib/view/projectarg/projectarg.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"
#include "systems/factory_work/run/said_page/said_page.h"

enum {
    RUN_TOOLS_ISSUES = 0,
    RUN_TOOLS_START = 1,
    RUN_TOOLS_STOP = 2,
    RUN_TOOLS_RUNS = 3,
    RUN_TOOLS_RUN = 4,
    RUN_TOOLS_LOG = 5,
    RUN_TOOLS_PUBLISH = 6,
    RUN_TOOLS_DISCARD = 7,
    RUN_TOOLS_RETRY = 8,
    RUN_TOOLS_PATCH = 9,
    RUN_TOOLS_SAID = 10,
    RUN_TOOLS_DISK = 11,
    RUN_TOOLS_AGAIN = 12,
    RUN_TOOLS_HOLD = PROJECTARG_TOOL_HOLD,
    RUN_TOOLS_OPEN = PROJECTARG_TOOL_OPEN,
    RUN_TOOLS_COUNT = 15
};

enum {
    RUN_TOOLS_WAITS = 8,
    RUN_TOOLS_MINUTES_MAX = 60,
    RUN_TOOLS_PART_BYTES = 31000,
    RUN_TOOLS_PART_ROWS = 4000,
    RUN_TOOLS_PART_WIDTH = 1000,
    RUN_TOOLS_PARTS_MAX = 1000,
    RUN_TOOLS_ARENA_BYTES = 65536,
    RUN_TOOLS_WAITS_BYTES = 216,
    RUN_TOOLS_STATE_BYTES = RUN_TOOLS_WAITS_BYTES + RUN_TOOLS_PATCH_BYTES,
    RUN_TOOLS_PROJECT_MAX = 999,
    RUN_TOOLS_SCRATCH_BYTES = 123040
};

typedef struct run_tools_wait {
    uint64_t call_seq;
    uint64_t conn;
    uint64_t project;
} run_tools_wait;

typedef struct run_tools_waits {
    run_tools_wait last;
    run_tools_wait open[RUN_TOOLS_WAITS];
} run_tools_waits;

typedef struct run_tools_state {
    run_tools_waits waits;
    run_tools_patch patch;
} run_tools_state;

typedef struct run_tools_scratch {
    _Alignas(16) unsigned char arena[RUN_TOOLS_ARENA_BYTES];
    char text[RUN_TOOLS_TEXT_BYTES];
    said_page_room words;
} run_tools_scratch;

_Static_assert(sizeof(run_tools_waits) == RUN_TOOLS_WAITS_BYTES, "the waits are 216 bytes");
_Static_assert(sizeof(run_tools_state) == RUN_TOOLS_STATE_BYTES, "the tools state is 8,424 bytes");
_Static_assert(sizeof(run_tools_scratch) == RUN_TOOLS_SCRATCH_BYTES, "the tools scratch is 123,040 bytes");

extern const declare_tool run_tools_rows[];
extern const declare_table run_tools_table;
extern const ev_module run_tools_module;

#endif
