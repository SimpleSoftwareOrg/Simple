#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_host_sizes.h"

typedef union club_scratch {
    mcpserve_scratch serve;
    reply_scratch reply;
    declare_scratch declare;
    signin_fetch_scratch fetch;
    signin_scratch signin;
    http_route_scratch route;
    unsigned char venue[VENUE_SCRATCH_BYTES];
    unsigned char money[MONEY_SCRATCH_BYTES];
    unsigned char outside[OUTSIDE_SCRATCH_BYTES];
    unsigned char inbox[INBOX_SCRATCH_BYTES];
    screens_ask_scratch screens;
} club_scratch;

_Static_assert(sizeof(club_scratch) == CLUB_SCRATCH_BYTES, "a program that opens the club as a file is told the same scratch");

static _Alignas(8) unsigned char club_memory[CLUB_MEMORY_BYTES];
static _Alignas(CLUB_ROOM_ALIGN) club_scratch club_room;
static _Alignas(8) evplan_kind club_kinds[CLUB_PLAN_KINDS];
static _Alignas(8) evplan_ref club_refs[CLUB_PLAN_REFS];
static _Alignas(8) evplan_instance club_instances[CLUB_PLAN_INSTANCES];
static evlink_head club_heads[CLUB_HEAD_ROWS];

const evhost_config club_host = {
    .application = &club_application,
    .tables = {.kinds = club_kinds, .kind_cap = CLUB_PLAN_KINDS, .refs = club_refs, .ref_cap = CLUB_PLAN_REFS,
               .instances = club_instances, .instance_cap = CLUB_PLAN_INSTANCES},
    .memory = {.bytes = club_memory, .size = sizeof club_memory},
    .scratch = &club_room,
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
