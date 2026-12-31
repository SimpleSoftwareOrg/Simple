#include <string.h>

#include "lib/drv/nodelink/tests/kit.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_MEMORY_BYTES = 512 * 1024,
    KIT_KINDS = 32,
    KIT_REFS = 32,
    KIT_INSTANCES = 4,
    KIT_BLOCK_BYTES = 512,
    KIT_TURNS_MOST = 4000
};

kit_env kit;

static _Alignas(16) unsigned char kit_disk[KIT_DATA_BYTES + 64 * 1024];
static _Alignas(8) unsigned char kit_memory[KIT_MEMORY_BYTES];
static _Alignas(8) unsigned char kit_scratch[64];
static evplan_kind kit_plan_kinds[KIT_KINDS];
static evplan_ref kit_plan_refs[KIT_REFS];
static evplan_instance kit_plan_instances[KIT_INSTANCES];
static rawfile_guard kit_guard;
static simrng_t kit_random;
static bool kit_locked;

static ports_lock_err_t kit_lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (kit_locked) {
        return PORTS_LOCK_E_BUSY;
    }
    kit_locked = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t kit_lock_release(void *context) {
    (void)context;
    if (!kit_locked) {
        return PORTS_LOCK_E_NOT_HELD;
    }
    kit_locked = false;
    return PORTS_LOCK_OK;
}

static bool kit_lock_held(void *context) {
    (void)context;
    return kit_locked;
}

static const ports_lock_ops_t kit_lock_ops = {kit_lock_acquire, kit_lock_release, kit_lock_held};

static evhost_config kit_host_config(void) {
    return (evhost_config){
        .application = &nodelink_kit_app, .files = simfs_port(&kit.files), .file_name = core_str_from_cstr("events"),
        .lock = {&kit_lock_ops, NULL}, .lock_key = core_str_from_cstr("events.lock"),
        .wall = simclock_wall_port(&kit.clock), .random = simrng_port(&kit_random),
        .outlet = {&kit.loop, drvloop_deliver}, .guard = &kit_guard,
        .tables = {kit_plan_kinds, KIT_KINDS, kit_plan_refs, KIT_REFS, kit_plan_instances, KIT_INSTANCES},
        .memory = {kit_memory, sizeof kit_memory}, .scratch = kit_scratch, .scratch_bytes = sizeof kit_scratch,
        .group_bytes = RAWFILE_MIN_GROUP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES,
        .block_bytes = KIT_BLOCK_BYTES, .group_steps = 8, .refusal_limit = 16,
        .reserve_bytes = 32 * KIT_BLOCK_BYTES, .check_states = true,
    };
}

static bool kit_start_link(void) {
    const nodelink_config config = {
        .host = &kit.host, .clock = simclock_port(&kit.clock), .wire = nodelink_kit_wire(), .watched = kit.watched,
        .kinds = {.system = KIT_SYSTEM, .report = KIT_REPORT, .refused = KIT_REFUSED,
                  .node_changed = KIT_NODE_CHANGED, .want = KIT_WANT},
    };
    return nodelink_init(&kit.link, &config);
}

static bool kit_start_loop(void) {
    const drv driver = nodelink_driver(&kit.link);
    const drv_binding binding = {.system = KIT_SYSTEM, .kind = KIT_WANT, .driver = 0};
    const drvloop_config config = {.host = &kit.host, .mono = simclock_port(&kit.clock), .drivers = &driver,
                                   .driver_count = 1, .bindings = &binding, .binding_count = 1};
    return drvloop_init(&kit.loop, &config);
}

bool nodelink_kit_start(void) {
    static evhost_config config;
    kit_app_reset();
    memset(&kit.host, 0, sizeof kit.host);
    if (!kit_start_link() || !kit_start_loop()) {
        return false;
    }
    config = kit_host_config();
    return evhost_open(&kit.host, &config, NULL) == EVHOST_OK;
}

void nodelink_kit_reset(void) {
    memset(&kit, 0, sizeof kit);
    kit_guard.poisoned = false;
    kit_locked = false;
    kit.watched = (1u << KIT_NODES) - 1u;
    testfit_sure(simfs_init(&kit.files, (simfs_storage){kit_disk, sizeof kit_disk}, 4, KIT_DATA_BYTES));
    simclock_init(&kit.clock, KIT_START_MS);
    simclock_wall_set(&kit.clock, 1700000000, 0);
    simrng_seed(&kit_random, 42);
    kit_wire_reset();
}

bool nodelink_kit_turn(void) {
    kit.turns++;
    return drvloop_turn(&kit.loop) == DRVLOOP_OK;
}

bool kit_run_until(uint64_t until_ms) {
    for (uint32_t count = 0; count < KIT_TURNS_MOST; count++) {
        if (kit_now() >= until_ms) {
            return true;
        }
        if (!nodelink_kit_turn()) {
            return false;
        }
    }
    return false;
}

bool kit_order_push(const kit_order *order) {
    const evhost_input input = {.system = KIT_SYSTEM, .kind = KIT_ORDER, .len = sizeof *order, .payload = order};
    return evhost_push(&kit.host, &input) == EVHOST_OK;
}
