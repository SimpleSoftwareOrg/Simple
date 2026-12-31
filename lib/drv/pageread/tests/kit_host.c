#include <string.h>

#include "lib/drv/pageread/tests/kit.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_MEM_BYTES = 4 * 1024 * 1024,
    KIT_KINDS_CAP = 32,
    KIT_REFS_CAP = 32,
    KIT_INST_CAP = 4
};

kit_env pageread_kit;

static _Alignas(16) unsigned char kit_event_mem[KIT_EVENT_DATA + 64 * 1024];
static _Alignas(16) unsigned char kit_blob_mem[KIT_BLOB_DATA + 64 * 1024];
static _Alignas(8) unsigned char kit_host_mem[KIT_MEM_BYTES];
static _Alignas(8) unsigned char kit_scratch[64];
static evplan_kind kit_plan_kinds[KIT_KINDS_CAP];
static evplan_ref kit_plan_refs[KIT_REFS_CAP];
static evplan_instance kit_plan_inst[KIT_INST_CAP];
static rawfile_guard kit_guard;
static simrng_t kit_rng;
static bool kit_lock_held;
static uint64_t kit_delivery_seq;

static const char kit_file_name[] = "events";
static const char kit_lock_name[] = "events.lock";

static ports_lock_err_t kit_lock_acquire(void *ctx, core_str_t key, uint64_t deadline) {
    (void)ctx;
    (void)key;
    (void)deadline;
    if (kit_lock_held) {
        return PORTS_LOCK_E_BUSY;
    }
    kit_lock_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t kit_lock_release(void *ctx) {
    (void)ctx;
    if (!kit_lock_held) {
        return PORTS_LOCK_E_NOT_HELD;
    }
    kit_lock_held = false;
    return PORTS_LOCK_OK;
}

static bool kit_lock_is_held(void *ctx) {
    (void)ctx;
    return kit_lock_held;
}

static const ports_lock_ops_t kit_lock_ops = {kit_lock_acquire, kit_lock_release, kit_lock_is_held};

static evhost_config kit_host_cfg(void) {
    return (evhost_config){
        .application = &kit_app, .files = simfs_port(&pageread_kit.event_fs),
        .file_name = core_str_from_cstr(kit_file_name), .lock = {&kit_lock_ops, NULL},
        .lock_key = core_str_from_cstr(kit_lock_name), .wall = simclock_wall_port(&pageread_kit.clock),
        .random = simrng_port(&kit_rng), .outlet = {&pageread_kit.loop, drvloop_deliver},
        .guard = &kit_guard, .tables = {kit_plan_kinds, KIT_KINDS_CAP, kit_plan_refs, KIT_REFS_CAP,
                                        kit_plan_inst, KIT_INST_CAP},
        .memory = {kit_host_mem, sizeof kit_host_mem}, .scratch = kit_scratch,
        .scratch_bytes = sizeof kit_scratch, .group_bytes = 4u * RAWFILE_MIN_GROUP_BYTES,
        .window_bytes = 4u * RAWFILE_MIN_WINDOW_BYTES, .block_bytes = 512u,
        .group_steps = 8u, .refusal_limit = 16u, .reserve_bytes = 16u * 32768u, .check_states = true,
    };
}

static pageread_config kit_driver_cfg(void) {
    return (pageread_config){
        .host = &pageread_kit.host,
        .mono = simclock_port(&pageread_kit.clock),
        .sys = &pageread_kit.sys,
        .sys_context = &pageread_kit.reader,
        .socket_path = core_str_from_cstr("/run/reader.sock"),
        .kinds = {KIT_SYSTEM, KIT_OUT_WANTED, KIT_OUT_CANCEL, KIT_IN_DONE},
    };
}

static bool kit_start_drivers(void) {
    blobs_kinds store_kinds[1] = {
        {.system = KIT_SYSTEM, .stored_kind = KIT_IN_BLOB_STORED, .stored_only = true},
    };
    blobs_config store_config = {
        .host = &pageread_kit.host, .files = simfs_port(&pageread_kit.blob_fs),
        .kinds = store_kinds, .kind_count = 1u, .windows = &pageread_kit.blob_windows,
    };
    pageread_config driver_config = kit_driver_cfg();
    return blobs_init(&pageread_kit.blob_store, &store_config) &&
           pageread_init(&pageread_kit.driver, &driver_config);
}

static bool kit_init_loop(void) {
    drv drivers[2] = {pageread_driver(&pageread_kit.driver), blobs_driver(&pageread_kit.blob_store)};
    drv_binding binds[2] = {{KIT_SYSTEM, KIT_OUT_WANTED, 0u, {0}}, {KIT_SYSTEM, KIT_OUT_CANCEL, 0u, {0}}};
    drvloop_config loop_config = {
        .host = &pageread_kit.host, .mono = simclock_port(&pageread_kit.clock),
        .drivers = drivers, .driver_count = 2u, .bindings = binds, .binding_count = 2u,
    };
    return drvloop_init(&pageread_kit.loop, &loop_config);
}

static bool kit_open_host(void) {
    evhost_config host_cfg = kit_host_cfg();
    evhost_set_blobs(&pageread_kit.host, blobs_window, &pageread_kit.blob_store);
    return evhost_open(&pageread_kit.host, &host_cfg, NULL) == EVHOST_OK;
}

void pageread_kit_reset(void) {
    memset(&pageread_kit.host, 0, sizeof pageread_kit.host);
    memset(&pageread_kit.loop, 0, sizeof pageread_kit.loop);
    kit_guard.poisoned = false;
    kit_lock_held = false;
    kit_delivery_seq = 0u;
    pageread_kit.blob_stream = 0u;
    readsim_reset(&pageread_kit.reader);
    pageread_kit.sys = readsim_sys();
    testfit_sure(simfs_init(&pageread_kit.event_fs, (simfs_storage){kit_event_mem, sizeof kit_event_mem}, 4u, KIT_EVENT_DATA));
    testfit_sure(simfs_init(&pageread_kit.blob_fs, (simfs_storage){kit_blob_mem, sizeof kit_blob_mem}, 16u, KIT_BLOB_DATA));
    simclock_init(&pageread_kit.clock, 1000u);
    simclock_wall_set(&pageread_kit.clock, 1700000000, 0u);
    simrng_seed(&kit_rng, 42u);
    pageread_kit_clear_panel();
}

bool pageread_kit_start(void) {
    if (!kit_start_drivers() || !kit_init_loop()) {
        return false;
    }
    return kit_open_host();
}

bool pageread_kit_restart(void) {
    evhost_close(&pageread_kit.host);
    memset(&pageread_kit.host, 0, sizeof pageread_kit.host);
    memset(&pageread_kit.loop, 0, sizeof pageread_kit.loop);
    return pageread_kit_start();
}

bool pageread_kit_run(void) {
    for (uint32_t index = 0u; index < 32u; index++) {
        evhost_rc ran = evhost_run(&pageread_kit.host, NULL);
        if (ran == EVHOST_IDLE) {
            return true;
        }
        if (ran != EVHOST_OK) {
            return false;
        }
    }
    return false;
}

void pageread_kit_turn(void) {
    testfit_sure(drvloop_turn(&pageread_kit.loop) != DRVLOOP_ARG);
}

bool pageread_kit_push(uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {KIT_SYSTEM, kind, len, payload};
    return evhost_push(&pageread_kit.host, &input) == EVHOST_OK;
}

bool pageread_kit_deliver(uint16_t kind, const void *payload, uint32_t len, bool again) {
    drv port = pageread_driver(&pageread_kit.driver);
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = KIT_SYSTEM;
    delivery.again = again;
    kit_delivery_seq++;
    delivery.head = (ev_head){.len = len, .kind = kind, .seq = kit_delivery_seq};
    delivery.payload = payload;
    return port.ops->take(port.self, &delivery);
}

bool pageread_kit_store(const char *text, unsigned char hash[PAGEREAD_HASH_BYTES]) {
    pageread_kit.blob_stream++;
    blobs_put_request put = {
        .system = KIT_SYSTEM, .kind = KIT_IN_BLOB_STORED, .source = IO_SOURCE_DRIVER,
        .stream = pageread_kit.blob_stream, .bytes = (const unsigned char *)text, .len = strlen(text),
    };
    return blobs_put(&pageread_kit.blob_store, &put, hash) && pageread_kit_run();
}
