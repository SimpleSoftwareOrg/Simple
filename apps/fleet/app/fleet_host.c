#include "apps/fleet/app/fleet_app.h"
#include "systems/fleet/system/fleet_system.h"

enum {
    FLEET_GROUP_BYTES = 1048576,
    FLEET_WINDOW_BYTES = 73728,
    FLEET_BLOCK_BYTES = 4096,
    FLEET_GROUP_STEPS = 64,
    FLEET_REFUSAL_LIMIT = 16,
    FLEET_WINDOWS = FLEET_HEAD + 2,
    FLEET_MEMORY_BYTES = FLEET_GROUP_BYTES + RAWFILE_COMMIT_BYTES + FLEET_WINDOWS * FLEET_WINDOW_BYTES + FLEET_INBOX_BYTES,
    FLEET_SCRATCH_BYTES = 4096
};

static const char fleet_file_name[] = "events.raw";

static _Alignas(8) unsigned char fleet_memory[FLEET_MEMORY_BYTES];
static _Alignas(16) unsigned char fleet_scratch[FLEET_SCRATCH_BYTES];
static _Alignas(8) evplan_kind fleet_kinds[FLEET_PLAN_KINDS];
static _Alignas(8) evplan_ref fleet_refs[FLEET_PLAN_REFS];
static _Alignas(8) evplan_instance fleet_instances[FLEET_PLAN_INSTANCES];

const evhost_config fleet_host = {
    .application = &fleet_application,
    .file_name = {.ptr = fleet_file_name, .len = sizeof fleet_file_name - 1},
    .tables = {.kinds = fleet_kinds,
               .kind_cap = FLEET_PLAN_KINDS,
               .refs = fleet_refs,
               .ref_cap = FLEET_PLAN_REFS,
               .instances = fleet_instances,
               .instance_cap = FLEET_PLAN_INSTANCES},
    .memory = {.bytes = fleet_memory, .size = sizeof fleet_memory},
    .scratch = fleet_scratch,
    .scratch_bytes = sizeof fleet_scratch,
    .group_bytes = FLEET_GROUP_BYTES,
    .window_bytes = FLEET_WINDOW_BYTES,
    .block_bytes = FLEET_BLOCK_BYTES,
    .group_steps = FLEET_GROUP_STEPS,
    .refusal_limit = FLEET_REFUSAL_LIMIT,
    .reserve_bytes = (uint64_t)FLEET_INBOX_INPUTS * FLEET_STEP_BYTES,
};
