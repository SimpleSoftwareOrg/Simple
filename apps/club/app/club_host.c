#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_host_sizes.h"

static _Alignas(8) unsigned char club_memory[CLUB_MEMORY_BYTES];
static _Alignas(16) club_scratch club_room;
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
