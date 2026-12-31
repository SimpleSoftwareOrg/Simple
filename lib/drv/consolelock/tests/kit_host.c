#include <string.h>

#include "lib/drv/consolelock/tests/kit.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum { CL_EVENT_DATA = 1024 * 1024, CL_LOCK_DATA = 4096, CL_MEM_BYTES = 512 * 1024 };

cl_kit_env consolelock_kit;

static _Alignas(16) unsigned char cl_event_mem[CL_EVENT_DATA + 64 * 1024];
static _Alignas(16) unsigned char cl_lock_mem[CL_LOCK_DATA + 4096];
static _Alignas(8) unsigned char cl_host_mem[CL_MEM_BYTES];
static _Alignas(8) unsigned char cl_scratch[64];
static evplan_kind cl_plan_kinds[16];
static evplan_ref cl_plan_refs[16];
static evplan_instance cl_plan_inst[4];
static rawfile_guard cl_guard;
static simrng_t cl_rng;
static bool cl_lock_held;
static uint64_t cl_delivery_seq;

static ports_lock_err_t cl_lock_acquire(void *ctx, core_str_t key, uint64_t deadline) {
    (void)ctx;
    (void)key;
    (void)deadline;
    if (cl_lock_held) {
        return PORTS_LOCK_E_BUSY;
    }
    cl_lock_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t cl_lock_release(void *ctx) {
    (void)ctx;
    if (!cl_lock_held) {
        return PORTS_LOCK_E_NOT_HELD;
    }
    cl_lock_held = false;
    return PORTS_LOCK_OK;
}

static bool cl_lock_is_held(void *ctx) {
    (void)ctx;
    return cl_lock_held;
}

static const ports_lock_ops_t cl_lock_ops = {cl_lock_acquire, cl_lock_release, cl_lock_is_held};

static consolelock_stat_rc cl_simfs_ovr_rc(cl_kit_override ovr) {
    if (ovr == CL_OVR_PERM)
        return CONSOLELOCK_STAT_PERM;
    if (ovr == CL_OVR_SYMLINK)
        return CONSOLELOCK_STAT_SYMLINK;
    return CONSOLELOCK_STAT_NOT_REGULAR;
}

static consolelock_stat_rc cl_simfs_probe(void *ctx, const char *path, uint32_t *out_uid) {
    cl_kit_env *env = ctx;
    ports_kfs_t files = simfs_port(&env->lock_fs);
    size_t size = 0u;
    env->probe_calls++;
    if (env->ovr != CL_OVR_NONE)
        return cl_simfs_ovr_rc(env->ovr);
    ports_kfs_err_t status = files.ops->read_all(files.ctx, core_str_from_cstr(path), (ports_room_t){NULL, 0u}, &size);
    if (status == PORTS_KFS_E_NOT_FOUND)
        return CONSOLELOCK_STAT_MISSING;
    if (status == PORTS_KFS_OK || status == PORTS_KFS_E_TOO_BIG) {
        *out_uid = env->sim_uid;
        return CONSOLELOCK_STAT_REGULAR;
    }
    return CONSOLELOCK_STAT_IO;
}

static const consolelock_stat_ops cl_simfs_stat_ops = {cl_simfs_probe};

void consolelock_kit_reset(uint32_t expected_uid, uint32_t sim_uid) {
    memset(&consolelock_kit.host, 0, sizeof consolelock_kit.host);
    memset(&consolelock_kit.loop, 0, sizeof consolelock_kit.loop);
    consolelock_kit.expected_uid = expected_uid;
    consolelock_kit.sim_uid = sim_uid;
    consolelock_kit.ovr = CL_OVR_NONE;
    consolelock_kit.probe_calls = 0u;
    cl_guard.poisoned = false;
    cl_lock_held = false;
    cl_delivery_seq = 0u;
    testfit_sure(simfs_init(&consolelock_kit.event_fs, (simfs_storage){cl_event_mem, sizeof cl_event_mem}, 4u, CL_EVENT_DATA));
    testfit_sure(simfs_init(&consolelock_kit.lock_fs, (simfs_storage){cl_lock_mem, sizeof cl_lock_mem}, 8u, CL_LOCK_DATA));
    simclock_init(&consolelock_kit.clock, 1000u);
    simclock_wall_set(&consolelock_kit.clock, 1700000000, 0u);
    simrng_seed(&cl_rng, 7u);
    consolelock_kit_clear_panel();
}

static evhost_config cl_host_cfg(void) {
    return (evhost_config){
        .application = &cl_kit_app, .files = simfs_port(&consolelock_kit.event_fs),
        .file_name = core_str_from_cstr("events"), .lock = {&cl_lock_ops, NULL},
        .lock_key = core_str_from_cstr("events.lock"), .wall = simclock_wall_port(&consolelock_kit.clock),
        .random = simrng_port(&cl_rng), .outlet = {&consolelock_kit.loop, drvloop_deliver},
        .guard = &cl_guard, .tables = {cl_plan_kinds, 16u, cl_plan_refs, 16u, cl_plan_inst, 4u},
        .memory = {cl_host_mem, sizeof cl_host_mem}, .scratch = cl_scratch,
        .scratch_bytes = sizeof cl_scratch, .group_bytes = RAWFILE_MIN_GROUP_BYTES,
        .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = 512u,
        .group_steps = 8u, .refusal_limit = 16u, .reserve_bytes = 32u * 256u, .check_states = true,
    };
}

static bool cl_open_host(void) {
    static evhost_config hcfg;
    hcfg = cl_host_cfg();
    return evhost_open(&consolelock_kit.host, &hcfg, NULL) == EVHOST_OK;
}

bool consolelock_kit_start(const char *lock_name) {
    consolelock_config cfg = {
        .host = &consolelock_kit.host,
        .stat_port = {&cl_simfs_stat_ops, &consolelock_kit},
        .kinds = {CL_KIT_SYSTEM, CL_KIT_OUT_PROBE, CL_KIT_IN_LOCKED, CL_KIT_IN_UNLOCKED},
        .lock_path = core_str_from_cstr(lock_name),
        .expected_uid = consolelock_kit.expected_uid,
    };
    drv drivers[1] = {consolelock_driver(&consolelock_kit.probe)};
    drv_binding binds[1] = {{CL_KIT_SYSTEM, CL_KIT_OUT_PROBE, 0u, {0}}};
    drvloop_config lcfg = {
        .host = &consolelock_kit.host, .mono = simclock_port(&consolelock_kit.clock),
        .drivers = drivers, .driver_count = 1u, .bindings = binds, .binding_count = 1u,
    };
    if (!consolelock_init(&consolelock_kit.probe, &cfg) || !drvloop_init(&consolelock_kit.loop, &lcfg)) {
        return false;
    }
    return cl_open_host();
}

void consolelock_kit_turn(void) {
    testfit_sure(drvloop_turn(&consolelock_kit.loop) != DRVLOOP_ARG);
}

bool consolelock_kit_run(void) {
    for (uint32_t idx = 0u; idx < 32u; idx++) {
        evhost_rc ran = evhost_run(&consolelock_kit.host, NULL);
        if (ran == EVHOST_IDLE) {
            return true;
        }
        if (ran != EVHOST_OK) {
            return false;
        }
    }
    return false;
}

bool consolelock_kit_push_probe(uint64_t probe_num) {
    consolelock_probe req = {.probe_num = probe_num};
    evhost_input input = {CL_KIT_SYSTEM, CL_KIT_ASK_PROBE, sizeof req, &req};
    return evhost_push(&consolelock_kit.host, &input) == EVHOST_OK;
}

bool consolelock_kit_deliver_raw(const void *payload, uint32_t len, bool again) {
    drv port = consolelock_driver(&consolelock_kit.probe);
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = CL_KIT_SYSTEM;
    delivery.again = again;
    cl_delivery_seq++;
    delivery.head = (ev_head){.len = len, .kind = CL_KIT_OUT_PROBE, .seq = cl_delivery_seq};
    delivery.payload = payload;
    return port.ops->take(port.self, &delivery);
}

void consolelock_kit_create_file(const char *name, const unsigned char *bytes, size_t len) {
    ports_kfs_t files = simfs_port(&consolelock_kit.lock_fs);
    (void)files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, len}, 0640u);
}

void consolelock_kit_remove_file(const char *name) {
    ports_kfs_t files = simfs_port(&consolelock_kit.lock_fs);
    (void)files.ops->remove(files.ctx, core_str_from_cstr(name));
}
