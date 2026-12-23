#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_CATALOG_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_brief_events.h"
#include "systems/factory_work/run/catalog/run_disk_events.h"
#include "systems/factory_work/run/catalog/run_limit_events.h"
#include "systems/factory_work/run/catalog/run_order_events.h"
#include "systems/factory_work/run/catalog/run_result_events.h"
#include "systems/factory_work/run/catalog/run_said_events.h"
#include "systems/factory_work/run/catalog/run_show_events.h"

enum {
    RUN_SCOPE = 3,
    RUN_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 0,
    RUN_REFUSED = RUN_SCOPE * EV_SCOPE_KINDS + 1,
    RUN_LOST = RUN_SCOPE * EV_SCOPE_KINDS + 2,
    RUN_PROC_START_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 3,
    RUN_PROC_STARTED = RUN_SCOPE * EV_SCOPE_KINDS + 4,
    RUN_PROC_OUTPUT_STORED = RUN_SCOPE * EV_SCOPE_KINDS + 5,
    RUN_PROC_EXITED = RUN_SCOPE * EV_SCOPE_KINDS + 6,
    RUN_PROC_KILL_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 7,
    RUN_PROC_KILLED = RUN_SCOPE * EV_SCOPE_KINDS + 8,
    RUN_PROC_TIMED_OUT = RUN_SCOPE * EV_SCOPE_KINDS + 9,
    RUN_PROC_UNKNOWN = RUN_SCOPE * EV_SCOPE_KINDS + 10,
    RUN_PROC_START_REFUSED = RUN_SCOPE * EV_SCOPE_KINDS + 11,
    RUN_CLOCK_TICK = RUN_SCOPE * EV_SCOPE_KINDS + 12,
    RUN_CLOCK_WAKE = RUN_SCOPE * EV_SCOPE_KINDS + 13,
    RUN_CONTAINER_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 14,
    RUN_CONTAINER_STOP = RUN_SCOPE * EV_SCOPE_KINDS + 15,
    RUN_OUTPUT_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 16,
    RUN_OUTPUT_WINDOW = RUN_SCOPE * EV_SCOPE_KINDS + 17,
    RUN_OUTPUT_INDEXED = RUN_SCOPE * EV_SCOPE_KINDS + 18,
    RUN_OUTPUT_DROPPED = RUN_SCOPE * EV_SCOPE_KINDS + 19,
    RUN_OUTPUT_READ = RUN_SCOPE * EV_SCOPE_KINDS + 20,
    RUN_SCREEN_PRESSED = RUN_SCOPE * EV_SCOPE_KINDS + 21,
    RUN_IO_BLOB_STORED = RUN_SCOPE * EV_SCOPE_KINDS + 22,
    RUN_CLONE_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 23,
    RUN_CLONE_BASED = RUN_SCOPE * EV_SCOPE_KINDS + 24,
    RUN_CLONE_SIZED = RUN_SCOPE * EV_SCOPE_KINDS + 25,
    RUN_CLONE_FAILED = RUN_SCOPE * EV_SCOPE_KINDS + 26,
    RUN_AGENT_READ = RUN_SCOPE * EV_SCOPE_KINDS + 27,
    RUN_AGENT_STEP = RUN_SCOPE * EV_SCOPE_KINDS + 28,
    RUN_AGENT_TOOL = RUN_SCOPE * EV_SCOPE_KINDS + 29,
    RUN_AGENT_USAGE = RUN_SCOPE * EV_SCOPE_KINDS + 30,
    RUN_AGENT_ENDED = RUN_SCOPE * EV_SCOPE_KINDS + 31,
    RUN_BRIEF_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 32,
    RUN_BRIEF_BASED = RUN_SCOPE * EV_SCOPE_KINDS + 33,
    RUN_BRIEF_COMPOSE = RUN_SCOPE * EV_SCOPE_KINDS + 34,
    RUN_BRIEF_READY = RUN_SCOPE * EV_SCOPE_KINDS + 35,
    RUN_BRIEF_FAILED = RUN_SCOPE * EV_SCOPE_KINDS + 36,
    RUN_IO_BLOB_PART = RUN_SCOPE * EV_SCOPE_KINDS + 37,
    RUN_IO_BLOB_CLOSE = RUN_SCOPE * EV_SCOPE_KINDS + 38,
    RUN_ASKED = RUN_SCOPE * EV_SCOPE_KINDS + 39,
    RUN_ANSWERED = RUN_SCOPE * EV_SCOPE_KINDS + 40,
    RUN_PATCH_READY = RUN_SCOPE * EV_SCOPE_KINDS + 41,
    RUN_PATCH_FAILED = RUN_SCOPE * EV_SCOPE_KINDS + 42,
    RUN_PUBLISH_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 43,
    RUN_PUBLISHED = RUN_SCOPE * EV_SCOPE_KINDS + 44,
    RUN_PUBLISH_FAILED = RUN_SCOPE * EV_SCOPE_KINDS + 45,
    RUN_PULL_SEEN = RUN_SCOPE * EV_SCOPE_KINDS + 46,
    RUN_DISCARD_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 47,
    RUN_DISCARDED = RUN_SCOPE * EV_SCOPE_KINDS + 48,
    RUN_ISSUES_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 49,
    RUN_ISSUES_LISTED = RUN_SCOPE * EV_SCOPE_KINDS + 50,
    RUN_ISSUES_FAILED = RUN_SCOPE * EV_SCOPE_KINDS + 51,
    RUN_CALL_ASKED = RUN_SCOPE * EV_SCOPE_KINDS + 52,
    RUN_CALL_REPLY = RUN_SCOPE * EV_SCOPE_KINDS + 53,
    RUN_DECLARE_ROW = RUN_SCOPE * EV_SCOPE_KINDS + 54,
    RUN_PATCH_CHECK = RUN_SCOPE * EV_SCOPE_KINDS + 55,
    RUN_PUBLISH_FOUND = RUN_SCOPE * EV_SCOPE_KINDS + 56,
    RUN_PULL_MERGE = RUN_SCOPE * EV_SCOPE_KINDS + 57,
    RUN_SHOW_ASKED = RUN_SCOPE * EV_SCOPE_KINDS + 58,
    RUN_SHOW_READ = RUN_SCOPE * EV_SCOPE_KINDS + 59,
    RUN_SHOW_PART = RUN_SCOPE * EV_SCOPE_KINDS + 60,
    RUN_REPORT_READ = RUN_SCOPE * EV_SCOPE_KINDS + 61,
    RUN_SAID_READY = RUN_SCOPE * EV_SCOPE_KINDS + 62,
    RUN_SAID_READ = RUN_SCOPE * EV_SCOPE_KINDS + 63,
    RUN_BRIEF_TITLED = RUN_SCOPE * EV_SCOPE_KINDS + 64,
    RUN_START_ASKED = RUN_SCOPE * EV_SCOPE_KINDS + 65,
    RUN_LIMITS_SET = RUN_SCOPE * EV_SCOPE_KINDS + 66,
    RUN_LIMITS_REACHED = RUN_SCOPE * EV_SCOPE_KINDS + 67,
    RUN_LIMIT = RUN_SCOPE * EV_SCOPE_KINDS + 68,
    RUN_DISK_FREE = RUN_SCOPE * EV_SCOPE_KINDS + 69,
    RUN_DISK_SIZE = RUN_SCOPE * EV_SCOPE_KINDS + 70,
    RUN_DISK_SAME = RUN_SCOPE * EV_SCOPE_KINDS + 71,
    RUN_DISK_WATCH = RUN_SCOPE * EV_SCOPE_KINDS + 72
};

enum { RUN_WANTED_BYTES = 64, RUN_REFUSED_BYTES = 24, RUN_LOST_BYTES = 40 };

enum { RUN_CONTAINER_WANTED_BYTES = 24, RUN_CONTAINER_STOP_BYTES = 8 };

enum {
    RUN_OUTPUT_WANTED_BYTES = 24,
    RUN_OUTPUT_WINDOW_BYTES = 48,
    RUN_OUTPUT_INDEXED_BYTES = 56,
    RUN_OUTPUT_DROPPED_BYTES = 24,
    RUN_OUTPUT_READ_BYTES = 88,
    RUN_OUTPUT_HASH_BYTES = 32,
    RUN_OUTPUT_WINDOWS = 2,
    RUN_OUTPUT_READ_HASH_BYTES = RUN_OUTPUT_WINDOWS * RUN_OUTPUT_HASH_BYTES
};

enum {
    RUN_OUTPUT_LINES_MAX = 48,
    RUN_OUTPUT_LINE_MAX = 1024,
    RUN_OUTPUT_MARK_BYTES = 3,
    RUN_OUTPUT_TEXT_MAX = RUN_OUTPUT_LINES_MAX * (RUN_OUTPUT_LINE_MAX + RUN_OUTPUT_MARK_BYTES + 1)
};

enum {
    RUN_OUTPUT_WHOLE = 0,
    RUN_OUTPUT_CUT = 1,
    RUN_OUTPUT_UNKNOWN = 2,
    RUN_OUTPUT_EVICTED = 3,
    RUN_OUTPUT_MISSING = 4
};

enum { RUN_OUTPUT_DROP_RUN = 1, RUN_OUTPUT_DROP_CHUNK = 2 };

enum { RUN_SCREEN_PRESSED_BYTES = 16, RUN_SCREEN_PRESSED_RESERVED = 7, RUN_BUTTON_START = 1, RUN_BUTTON_STOP = 2 };

enum {
    RUN_CLONE_WANTED_BYTES = 64,
    RUN_CLONE_BASED_BYTES = 48,
    RUN_CLONE_SIZED_BYTES = 16,
    RUN_CLONE_FAILED_BYTES = 24,
    RUN_CLONE_HEX = 40,
    RUN_CLONE_WANTED_RESERVED = 4,
    RUN_CLONE_FAILED_RESERVED = 6,
    RUN_CLONE_LAST_STEP = 6
};

enum {
    RUN_CLONE_WHY_BAD = 1,
    RUN_CLONE_WHY_TAKEN = 2,
    RUN_CLONE_WHY_FULL = 3,
    RUN_CLONE_WHY_REFUSED = 4,
    RUN_CLONE_WHY_EXIT = 5,
    RUN_CLONE_WHY_ENDED = 6,
    RUN_CLONE_WHY_OUTPUT = 7,
    RUN_CLONE_WHY_MISMATCH = 8,
    RUN_CLONE_WHY_STOPPED = 9
};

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
    RUN_AGENT_CAUSE_SILENT = 13
};

enum { RUN_REFUSED_AT_CAPACITY = 1, RUN_REFUSED_DUPLICATE = 2 };

enum { RUN_LOST_RESTARTED = 1, RUN_LOST_DEADLINE = 2 };

typedef struct run_wanted {
    uint64_t run_id;
    uint64_t task_id;
    uint32_t wall_limit_ms;
    uint32_t cpu_limit_ms;
    uint64_t mem_limit_bytes;
    uint64_t output_limit_bytes;
    uint32_t output_limit_chunks;
    uint16_t arg_count;
    uint16_t program_bytes;
    uint16_t cwd_bytes;
    uint16_t cred_ref_bytes;
    uint32_t args_bytes;
    uint8_t stream_mask;
    uint8_t reserved[7];
} run_wanted;

typedef struct run_refused {
    uint64_t run_id;
    uint64_t task_id;
    uint8_t reason;
    uint8_t reserved[7];
} run_refused;

typedef struct run_lost {
    uint64_t task_id;
    uint64_t run_id;
    uint64_t request_seq;
    uint64_t starts;
    uint16_t request_kind;
    uint8_t reason;
    uint8_t reserved[5];
} run_lost;

typedef struct run_container_wanted {
    uint64_t run_id;
    uint64_t task_id;
    uint32_t wall_limit_ms;
    uint8_t reserved[4];
} run_container_wanted;

typedef struct run_container_stop {
    uint64_t run_id;
} run_container_stop;

_Static_assert(sizeof(run_wanted) == RUN_WANTED_BYTES, "run.wanted is 64 bytes");
_Static_assert(sizeof(run_container_wanted) == RUN_CONTAINER_WANTED_BYTES, "run.container.wanted is 24 bytes");
_Static_assert(offsetof(run_container_wanted, wall_limit_ms) == 16, "run.container.wanted.wall_limit_ms at 16");
_Static_assert(sizeof(run_container_stop) == RUN_CONTAINER_STOP_BYTES, "run.container.stop is 8 bytes");

typedef struct run_output_wanted {
    uint64_t run_id;
    uint64_t first;
    uint32_t count;
    uint8_t stream;
    uint8_t from_end;
    uint8_t reserved[2];
} run_output_wanted;

typedef struct run_output_window {
    uint64_t run_id;
    uint64_t first;
    uint64_t total;
    uint64_t kept_from;
    uint32_t count;
    uint32_t text_bytes;
    uint8_t stream;
    uint8_t status;
    uint8_t reserved[6];
} run_output_window;

typedef struct run_output_indexed {
    uint64_t run_id;
    uint32_t index;
    uint32_t lines;
    uint8_t stream;
    uint8_t open;
    uint8_t missing;
    uint8_t reserved[5];
    uint8_t hash[RUN_OUTPUT_HASH_BYTES];
} run_output_indexed;

typedef struct run_output_dropped {
    uint64_t run_id;
    uint64_t lines;
    uint32_t chunks;
    uint8_t stream;
    uint8_t reason;
    uint8_t reserved[2];
} run_output_dropped;

typedef struct run_output_read {
    uint64_t run_id;
    uint64_t first;
    uint32_t count;
    uint8_t stream;
    uint8_t from_end;
    uint8_t reserved[2];
    uint8_t hashes[RUN_OUTPUT_READ_HASH_BYTES];
} run_output_read;

_Static_assert(sizeof(run_output_wanted) == RUN_OUTPUT_WANTED_BYTES, "run.output.wanted is 24 bytes");
_Static_assert(sizeof(run_output_window) == RUN_OUTPUT_WINDOW_BYTES, "run.output.window is 48 bytes");
_Static_assert(sizeof(run_output_indexed) == RUN_OUTPUT_INDEXED_BYTES, "run.output.indexed is 56 bytes");
_Static_assert(sizeof(run_output_dropped) == RUN_OUTPUT_DROPPED_BYTES, "run.output.dropped is 24 bytes");
_Static_assert(sizeof(run_output_read) == RUN_OUTPUT_READ_BYTES, "run.output.read is 88 bytes");
_Static_assert(RUN_OUTPUT_WINDOW_BYTES + RUN_OUTPUT_TEXT_MAX <= EV_MAX_PAYLOAD_BYTES, "a window fits one event");

typedef struct run_screen_pressed {
    uint64_t conn;
    uint8_t button;
    uint8_t reserved[RUN_SCREEN_PRESSED_RESERVED];
} run_screen_pressed;

_Static_assert(sizeof(run_screen_pressed) == RUN_SCREEN_PRESSED_BYTES, "run.screen.pressed is 16 bytes");

typedef struct run_clone_wanted {
    uint64_t run_id;
    uint64_t task_id;
    uint32_t wall_limit_ms;
    uint8_t reserved[RUN_CLONE_WANTED_RESERVED];
    char base[RUN_CLONE_HEX];
} run_clone_wanted;

typedef struct run_clone_based {
    uint64_t run_id;
    char base[RUN_CLONE_HEX];
} run_clone_based;

typedef struct run_clone_sized {
    uint64_t run_id;
    uint64_t bytes;
} run_clone_sized;

typedef struct run_clone_failed {
    uint64_t run_id;
    uint64_t task_id;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved[RUN_CLONE_FAILED_RESERVED];
} run_clone_failed;

_Static_assert(sizeof(run_clone_wanted) == RUN_CLONE_WANTED_BYTES, "run.clone.wanted is 64 bytes");
_Static_assert(offsetof(run_clone_wanted, base) == 24, "run.clone.wanted.base at 24");
_Static_assert(sizeof(run_clone_based) == RUN_CLONE_BASED_BYTES, "run.clone.based is 48 bytes");
_Static_assert(sizeof(run_clone_sized) == RUN_CLONE_SIZED_BYTES, "run.clone.sized is 16 bytes");
_Static_assert(sizeof(run_clone_failed) == RUN_CLONE_FAILED_BYTES, "run.clone.failed is 24 bytes");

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
_Static_assert(offsetof(run_wanted, wall_limit_ms) == 16, "run.wanted.wall_limit_ms at 16");
_Static_assert(offsetof(run_wanted, arg_count) == 44, "run.wanted.arg_count at 44");
_Static_assert(offsetof(run_wanted, args_bytes) == 52, "run.wanted.args_bytes at 52");
_Static_assert(offsetof(run_wanted, stream_mask) == 56, "run.wanted.stream_mask at 56");
_Static_assert(sizeof(run_refused) == RUN_REFUSED_BYTES, "run.refused is 24 bytes");
_Static_assert(offsetof(run_refused, reason) == 16, "run.refused.reason at 16");
_Static_assert(sizeof(run_lost) == RUN_LOST_BYTES, "run.lost is 40 bytes");
_Static_assert(offsetof(run_lost, request_kind) == 32, "run.lost.request_kind at 32");
_Static_assert(offsetof(run_lost, reason) == 34, "run.lost.reason at 34");

extern const ev_entry run_wanted_entry;
extern const ev_entry run_refused_entry;
extern const ev_entry run_lost_entry;
extern const ev_entry run_container_wanted_entry;
extern const ev_entry run_container_stop_entry;
extern const ev_entry run_output_wanted_entry;
extern const ev_entry run_output_window_entry;
extern const ev_entry run_output_indexed_entry;
extern const ev_entry run_output_dropped_entry;
extern const ev_entry run_output_read_entry;
extern const ev_entry run_screen_pressed_entry;
extern const ev_entry run_clone_wanted_entry;
extern const ev_entry run_clone_based_entry;
extern const ev_entry run_clone_sized_entry;
extern const ev_entry run_clone_failed_entry;
extern const ev_entry run_agent_read_entry;
extern const ev_entry run_agent_step_entry;
extern const ev_entry run_agent_tool_entry;
extern const ev_entry run_agent_usage_entry;
extern const ev_entry run_agent_ended_entry;
extern const ev_catalog factory_run_catalog;

#endif
