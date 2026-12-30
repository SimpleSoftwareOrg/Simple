#ifndef LIB_MOD_MCPSERVE_MCPSERVE_H
#define LIB_MOD_MCPSERVE_MCPSERVE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    MCPSERVE_CALLS_MAX = 4,
    MCPSERVE_WAIT_S = 100,
    MCPSERVE_SYSTEMS_SERVED = 12,
    MCPSERVE_PART_BYTES = 65480,
    MCPSERVE_PARTS_MAX = 5,
    MCPSERVE_CALL_RESERVED_BYTES = 4,
    MCPSERVE_SEEN_RESERVED_BYTES = 7,
    MCPSERVE_ENVELOPE_SLOT_FIRST = 22,
    MCPSERVE_EVERY_SYSTEM = 0x1ffe,
    MCPSERVE_BLOB_PART_SLOT = 36,
    MCPSERVE_BLOB_CLOSE_SLOT = 37,
    MCPSERVE_SEND_BLOB_SLOT = 39,
    MCPSERVE_KEPT_ROWS = 16,
    MCPSERVE_KEPT_LEAST = 16384,
    MCPSERVE_HASH_BYTES = 32,
    MCPSERVE_STREAM_BYTES = 8
};

enum { MCPSERVE_KEPT_FREE, MCPSERVE_KEPT_STORED, MCPSERVE_KEPT_FAILED, MCPSERVE_KEPT_ONCE, MCPSERVE_KEPT_STREAMING };

enum {
    MCPSERVE_ARENA_BYTES = 1048576,
    MCPSERVE_TEXT_BYTES = 32768,
    MCPSERVE_BODY_BYTES = 262144,
    MCPSERVE_ARGS_BYTES = 65536,
    MCPSERVE_ANSWER_BYTES = 262400
};

typedef struct mcpserve_call {
    mcpserve_pending pending;
    uint64_t opened_seq;
    uint64_t envelope_seq;
    uint64_t ask_seq;
    uint32_t person;
    uint32_t left_s;
    uint8_t used;
    uint8_t fresh;
    uint8_t refused;
    uint8_t caller;
    uint8_t reserved[MCPSERVE_CALL_RESERVED_BYTES];
    unsigned char tail[MCPSERVE_PENDING_TAIL_MAX];
} mcpserve_call;

typedef struct mcpserve_calls {
    uint64_t starts;
    uint64_t stash_conn;
    uint64_t stash_seq;
    uint32_t ignored;
    uint32_t damaged;
    uint32_t full;
    uint32_t reserved;
    mcpserve_call calls[MCPSERVE_CALLS_MAX];
    uint32_t wake_s;
    uint32_t held_timeouts;
    uint64_t seen_seq;
    uint64_t seen_conn;
    uint8_t seen_caller;
    uint8_t seen_reserved[MCPSERVE_SEEN_RESERVED_BYTES];
} mcpserve_calls;

typedef struct mcpserve_kept_row {
    uint64_t stream;
    uint64_t conn;
    uint32_t bytes;
    uint8_t phase;
    uint8_t reserved[3];
    uint8_t hash[MCPSERVE_HASH_BYTES];
} mcpserve_kept_row;

typedef struct mcpserve_kept {
    uint32_t next;
    uint32_t failed;
    mcpserve_kept_row rows[MCPSERVE_KEPT_ROWS];
} mcpserve_kept;

typedef struct mcpserve_directory mcpserve_directory;

typedef struct mcpserve_state {
    mcpserve_calls calls;
    mcpserve_kept kept;
} mcpserve_state;

typedef struct mcpserve_scratch {
    _Alignas(16) unsigned char arena[MCPSERVE_ARENA_BYTES];
    char text[MCPSERVE_TEXT_BYTES];
    char body[MCPSERVE_BODY_BYTES];
    char args[MCPSERVE_ARGS_BYTES];
    char answer[MCPSERVE_ANSWER_BYTES];
    mcpwrap_server server;
} mcpserve_scratch;

_Static_assert(sizeof(mcpserve_call) == 65544, "a call is 65,544 bytes");
_Static_assert(offsetof(mcpserve_call, opened_seq) == 40, "mcpserve_call.opened_seq is at 40");
_Static_assert(offsetof(mcpserve_call, envelope_seq) == 48, "mcpserve_call.envelope_seq is at 48");
_Static_assert(offsetof(mcpserve_call, ask_seq) == 56, "mcpserve_call.ask_seq is at 56");
_Static_assert(offsetof(mcpserve_call, person) == 64, "mcpserve_call.person is at 64");
_Static_assert(offsetof(mcpserve_call, left_s) == 68, "mcpserve_call.left_s is at 68");
_Static_assert(offsetof(mcpserve_call, used) == 72, "mcpserve_call.used is at 72");
_Static_assert(offsetof(mcpserve_call, fresh) == 73, "mcpserve_call.fresh is at 73");
_Static_assert(offsetof(mcpserve_call, refused) == 74, "mcpserve_call.refused is at 74");
_Static_assert(offsetof(mcpserve_call, caller) == 75, "mcpserve_call.caller is at 75");
_Static_assert(offsetof(mcpserve_call, tail) == 80, "mcpserve_call.tail is at 80");
_Static_assert(sizeof(mcpserve_calls) == 262248, "the call table is 262,248 bytes");
_Static_assert(offsetof(mcpserve_calls, calls) == 40, "mcpserve_calls.calls is at 40");
_Static_assert(offsetof(mcpserve_calls, wake_s) == 262216, "mcpserve_calls.wake_s is at 262,216");
_Static_assert(offsetof(mcpserve_calls, held_timeouts) == 262220, "mcpserve_calls.held_timeouts is at 262,220");
_Static_assert(offsetof(mcpserve_calls, seen_seq) == 262224, "mcpserve_calls.seen_seq is at 262,224");
_Static_assert(offsetof(mcpserve_calls, seen_conn) == 262232, "mcpserve_calls.seen_conn is at 262,232");
_Static_assert(offsetof(mcpserve_calls, seen_caller) == 262240, "mcpserve_calls.seen_caller is at 262,240");
_Static_assert(offsetof(mcpserve_calls, seen_reserved) == 262241, "mcpserve_calls.seen_reserved is at 262,241");
_Static_assert(sizeof(mcpserve_kept_row) == 56, "a kept answer is 56 bytes");
_Static_assert(sizeof(mcpserve_kept) == 904, "the kept answers are 904 bytes");
_Static_assert(offsetof(mcpserve_state, kept) == 262248, "the kept answers follow the call table");
_Static_assert(sizeof(mcpserve_state) == 263152, "the state is 263,152 bytes");
_Static_assert(sizeof(mcpwrap_server) == 45056, "the server view is 45,056 bytes");
_Static_assert(MCPWRAP_TOOLS == ENDPOINTS_TOOLS_MAX && MCPWRAP_FAMILIES == ENDPOINTS_FAMILIES_MAX && MCPWRAP_ACTIONS == ENDPOINTS_ACTIONS_MAX,
               "the served view holds every row of the endpoint table");
_Static_assert(MCPSERVE_TOOL_MAX == ENDPOINTS_TOOLS_MAX - 1, "a pending call names any tool of the endpoint table");
_Static_assert(MCPSERVE_FAMILY_MAX == ENDPOINTS_FAMILIES_MAX - 1, "a pending call names any family of the endpoint table");
_Static_assert(MCPSERVE_ACTION_MAX == ENDPOINTS_ACTIONS_MAX - 1, "a pending call names any action of the endpoint table");
_Static_assert(sizeof(mcpserve_scratch) == 1716480, "the scratch is 1,716,480 bytes");
_Static_assert(MCPSERVE_SYSTEMS_SERVED <= EV_MAX_SYSTEMS, "every served system is a system number");
_Static_assert(MCPSERVE_SYSTEMS_SERVED < 32, "a served system is a bit of a 32-bit mask");
_Static_assert(MCPSERVE_EVERY_SYSTEM == (1u << (MCPSERVE_SYSTEMS_SERVED + 1u)) - 2u, "every served system is one bit");

extern const ev_module mcpserve_module;

__attribute__((warn_unused_result)) uint32_t mcpserve_served_systems(const ev_view *view);
extern const clockwake_probe mcpserve_clock_probe;

__attribute__((warn_unused_result)) clockwake_need mcpserve_need(const mcpserve_calls *calls, const mcpserve_directory *emails);
__attribute__((warn_unused_result)) clockwake_need mcpserve_need_view(const ev_view *view, int64_t time_us);

#endif
