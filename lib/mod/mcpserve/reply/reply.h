#ifndef LIB_MOD_MCPSERVE_REPLY_REPLY_H
#define LIB_MOD_MCPSERVE_REPLY_REPLY_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    REPLY_CALLS_MAX = 4,
    REPLY_PART_BYTES = 65480,
    REPLY_PARTS_MAX = 4,
    REPLY_CALL_RESERVED_BYTES = 4,
    REPLY_SEEN_RESERVED_BYTES = 7
};

enum {
    REPLY_ARENA_BYTES = 1048576,
    REPLY_TEXT_BYTES = 32768,
    REPLY_BODY_BYTES = 262144,
    REPLY_ARGS_BYTES = 65536,
    REPLY_ANSWER_BYTES = 262400
};

typedef struct reply_call {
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
    uint8_t reserved[REPLY_CALL_RESERVED_BYTES];
    unsigned char tail[MCPSERVE_PENDING_TAIL_MAX];
} reply_call;

typedef struct reply_calls {
    uint64_t starts;
    uint64_t stash_conn;
    uint64_t stash_seq;
    uint32_t ignored;
    uint32_t damaged;
    uint32_t full;
    uint32_t reserved;
    reply_call calls[REPLY_CALLS_MAX];
    uint32_t wake_s;
    uint32_t held_timeouts;
    uint64_t seen_seq;
    uint64_t seen_conn;
    uint8_t seen_caller;
    uint8_t seen_reserved[REPLY_SEEN_RESERVED_BYTES];
} reply_calls;

typedef struct reply_scratch {
    _Alignas(16) unsigned char arena[REPLY_ARENA_BYTES];
    char text[REPLY_TEXT_BYTES];
    char body[REPLY_BODY_BYTES];
    char args[REPLY_ARGS_BYTES];
    char answer[REPLY_ANSWER_BYTES];
    mcpwrap_server server;
} reply_scratch;

_Static_assert(sizeof(reply_call) == 65544, "a call is 65,544 bytes, as mcpserve_call");
_Static_assert(offsetof(reply_call, pending) == 0, "reply_call.pending is at 0");
_Static_assert(offsetof(reply_call, opened_seq) == 40, "reply_call.opened_seq is at 40");
_Static_assert(offsetof(reply_call, envelope_seq) == 48, "reply_call.envelope_seq is at 48");
_Static_assert(offsetof(reply_call, ask_seq) == 56, "reply_call.ask_seq is at 56");
_Static_assert(offsetof(reply_call, person) == 64, "reply_call.person is at 64");
_Static_assert(offsetof(reply_call, left_s) == 68, "reply_call.left_s is at 68");
_Static_assert(offsetof(reply_call, used) == 72, "reply_call.used is at 72");
_Static_assert(offsetof(reply_call, fresh) == 73, "reply_call.fresh is at 73");
_Static_assert(offsetof(reply_call, refused) == 74, "reply_call.refused is at 74");
_Static_assert(offsetof(reply_call, caller) == 75, "reply_call.caller is at 75");
_Static_assert(offsetof(reply_call, reserved) == 76, "reply_call.reserved is at 76");
_Static_assert(offsetof(reply_call, tail) == 80, "reply_call.tail is at 80");
_Static_assert(sizeof(reply_calls) == 262248, "the call table is 262,248 bytes, as mcpserve_calls");
_Static_assert(offsetof(reply_calls, stash_conn) == 8, "reply_calls.stash_conn is at 8");
_Static_assert(offsetof(reply_calls, stash_seq) == 16, "reply_calls.stash_seq is at 16");
_Static_assert(offsetof(reply_calls, ignored) == 24, "reply_calls.ignored is at 24");
_Static_assert(offsetof(reply_calls, damaged) == 28, "reply_calls.damaged is at 28");
_Static_assert(offsetof(reply_calls, full) == 32, "reply_calls.full is at 32");
_Static_assert(offsetof(reply_calls, calls) == 40, "reply_calls.calls is at 40");
_Static_assert(offsetof(reply_calls, wake_s) == 262216, "reply_calls.wake_s is at 262,216");
_Static_assert(offsetof(reply_calls, held_timeouts) == 262220, "reply_calls.held_timeouts is at 262,220");
_Static_assert(offsetof(reply_calls, seen_seq) == 262224, "reply_calls.seen_seq is at 262,224");
_Static_assert(offsetof(reply_calls, seen_conn) == 262232, "reply_calls.seen_conn is at 262,232");
_Static_assert(offsetof(reply_calls, seen_caller) == 262240, "reply_calls.seen_caller is at 262,240");
_Static_assert(offsetof(reply_calls, seen_reserved) == 262241, "reply_calls.seen_reserved is at 262,241");
_Static_assert(sizeof(mcpwrap_server) == 45056, "the server view is 45,056 bytes");
_Static_assert(MCPWRAP_TOOLS == ENDPOINTS_TOOLS_MAX && MCPWRAP_FAMILIES == ENDPOINTS_FAMILIES_MAX && MCPWRAP_ACTIONS == ENDPOINTS_ACTIONS_MAX,
               "the served view holds every row of the endpoint table");
_Static_assert(sizeof(reply_scratch) == 1716480, "the scratch is 1,716,480 bytes, as mcpserve_scratch");

extern const ev_module reply_module;

#endif
