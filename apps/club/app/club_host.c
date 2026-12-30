#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_host_sizes.h"

_Static_assert(sizeof(mcpserve_scratch) <= CLUB_SCRATCH_BYTES && _Alignof(mcpserve_scratch) <= CLUB_ROOM_ALIGN,
               "mcpserve scratch fits club_room");
_Static_assert(sizeof(reply_scratch) <= CLUB_SCRATCH_BYTES && _Alignof(reply_scratch) <= CLUB_ROOM_ALIGN,
               "reply scratch fits club_room");
_Static_assert(sizeof(declare_scratch) <= CLUB_SCRATCH_BYTES && _Alignof(declare_scratch) <= CLUB_ROOM_ALIGN,
               "declare scratch fits club_room");
_Static_assert(sizeof(signin_fetch_scratch) <= CLUB_SCRATCH_BYTES && _Alignof(signin_fetch_scratch) <= CLUB_ROOM_ALIGN,
               "signin fetch scratch fits club_room");
_Static_assert(sizeof(signin_scratch) <= CLUB_SCRATCH_BYTES && _Alignof(signin_scratch) <= CLUB_ROOM_ALIGN,
               "signin scratch fits club_room");
_Static_assert(sizeof(http_route_scratch) <= CLUB_SCRATCH_BYTES && _Alignof(http_route_scratch) <= CLUB_ROOM_ALIGN,
               "http route scratch fits club_room");
_Static_assert(sizeof(screens_ask_scratch) <= CLUB_SCRATCH_BYTES && _Alignof(screens_ask_scratch) <= CLUB_ROOM_ALIGN,
               "screens ask scratch fits club_room");
_Static_assert(VENUE_SCRATCH_BYTES <= CLUB_SCRATCH_BYTES && MONEY_SCRATCH_BYTES <= CLUB_SCRATCH_BYTES &&
                   OUTSIDE_SCRATCH_BYTES <= CLUB_SCRATCH_BYTES && INBOX_SCRATCH_BYTES <= CLUB_SCRATCH_BYTES,
               "system scratches fit club_room");

static _Alignas(8) unsigned char club_memory[CLUB_MEMORY_BYTES];
static _Alignas(CLUB_ROOM_ALIGN) unsigned char club_room[CLUB_SCRATCH_BYTES];
static _Alignas(8) evplan_kind club_kinds[CLUB_PLAN_KINDS];
static _Alignas(8) evplan_ref club_refs[CLUB_PLAN_REFS];
static _Alignas(8) evplan_instance club_instances[CLUB_PLAN_INSTANCES];
static evlink_head club_heads[CLUB_HEAD_ROWS];

const evhost_config club_host = {
    .application = &club_application,
    .tables = {.kinds = club_kinds, .kind_cap = CLUB_PLAN_KINDS, .refs = club_refs, .ref_cap = CLUB_PLAN_REFS,
               .instances = club_instances, .instance_cap = CLUB_PLAN_INSTANCES},
    .memory = {.bytes = club_memory, .size = sizeof club_memory},
    .scratch = club_room,
    .scratch_bytes = sizeof club_room,
    .group_bytes = CLUB_GROUP_BYTES,
    .window_bytes = CLUB_WINDOW_BYTES,
    .block_bytes = CLUB_BLOCK_BYTES,
    .group_steps = CLUB_GROUP_STEPS,
    .wait_kinds = club_waits,
    .wait_kind_count = CLUB_HOST_WAITS,
    .head_rows = club_heads,
    .head_cap = CLUB_HEAD_ROWS,
};
