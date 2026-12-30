#include <stddef.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/demo_served_sizes.h"

static _Alignas(8) unsigned char served_memory[SERVED_MEMORY_BYTES];
static _Alignas(SERVED_ROOM_ALIGN) unsigned char served_room[SERVED_SCRATCH_BYTES];
static _Alignas(8) evplan_kind served_kinds[DEMO_SERVED_PLAN_KINDS];
static _Alignas(8) evplan_ref served_refs[DEMO_SERVED_PLAN_REFS];
static _Alignas(8) evplan_instance served_instances[DEMO_SERVED_PLAN_INSTANCES];

const evhost_config demo_served_host = {
    .application = &demo_served_application,
    .tables = {.kinds = served_kinds, .kind_cap = DEMO_SERVED_PLAN_KINDS, .refs = served_refs,
               .ref_cap = DEMO_SERVED_PLAN_REFS, .instances = served_instances,
               .instance_cap = DEMO_SERVED_PLAN_INSTANCES},
    .memory = {.bytes = served_memory, .size = sizeof served_memory},
    .scratch = served_room,
    .scratch_bytes = sizeof served_room,
    .group_bytes = SERVED_GROUP_BYTES,
    .window_bytes = SERVED_WINDOW_BYTES,
    .block_bytes = SERVED_BLOCK_BYTES,
    .group_steps = SERVED_GROUP_STEPS,
};
