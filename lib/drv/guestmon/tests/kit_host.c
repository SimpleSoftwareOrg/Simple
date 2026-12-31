#include <string.h>

#include "lib/drv/guestmon/tests/kit.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_EVENT_DATA = 1024 * 1024,
    KIT_BLOB_DATA = 2 * 1024 * 1024,
    KIT_SHOT_DATA = 2 * 1024 * 1024,
    KIT_MEM_BYTES = 512 * 1024,
    KIT_KINDS_CAP = 32,
    KIT_REFS_CAP = 32,
    KIT_INST_CAP = 4,
    KIT_STEPS_CAP = 16,
    KIT_LARGE_SHOT = 1048577
};

kit_env guestmon_kit;

static _Alignas(16) unsigned char kit_event_mem[KIT_EVENT_DATA + 64 * 1024];
static _Alignas(16) unsigned char kit_blob_mem[KIT_BLOB_DATA + 64 * 1024];
static _Alignas(16) unsigned char kit_shot_mem[KIT_SHOT_DATA + 64 * 1024];
static _Alignas(8) unsigned char kit_host_mem[KIT_MEM_BYTES];
static _Alignas(8) unsigned char kit_scratch[64];
static _Alignas(16) unsigned char kit_shot_payload[KIT_LARGE_SHOT];
static evplan_kind kit_plan_kinds[KIT_KINDS_CAP];
static evplan_ref kit_plan_refs[KIT_REFS_CAP];
static evplan_instance kit_plan_inst[KIT_INST_CAP];
static qmpsim_step kit_steps[KIT_STEPS_CAP];
static rawfile_guard kit_guard;
static simrng_t kit_rng;
static bool kit_lock_held;
static uint32_t kit_timeout_cfg;
static uint64_t kit_delivery_seq;

static const char kit_file_name[] = "events";
static const char kit_lock_name[] = "events.lock";
static const char kit_sock_path[] = "sim.qmp";
static const char kit_shot_dir[] = "/var/shots";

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

static void kit_apply_shot(kit_env *env) {
    if (env->shot_mode == KIT_SHOT_WRITE_TOO_LARGE) {
        memset(kit_shot_payload, env->shot_fill, KIT_LARGE_SHOT);
        guestmon_kit_write_shot(env->last_shot_name, kit_shot_payload, KIT_LARGE_SHOT);
    } else if (env->shot_mode == KIT_SHOT_WRITE_EMPTY) {
        guestmon_kit_write_shot(env->last_shot_name, kit_shot_payload, 0u);
    } else if (env->shot_mode == KIT_SHOT_WRITE_OK) {
        memset(kit_shot_payload, env->shot_fill, env->shot_size);
        testfit_sure(simforeign_picture_head(kit_shot_payload, env->shot_size, env->shot_width, 800u) > 0u);
        guestmon_kit_write_shot(env->last_shot_name, kit_shot_payload, env->shot_size);
    } else if (env->shot_mode == KIT_SHOT_WRITE_TEXT) {
        static const unsigned char text[] = "a text with the name of a picture, longer than its head";
        guestmon_kit_write_shot(env->last_shot_name, text, sizeof text);
    }
    env->shot_mode = KIT_SHOT_NONE;
}

static void kit_maybe_write_shot(kit_env *env) {
    core_str_t rec = qmpsim_recorded(&env->peer);
    if (env->shot_mode == KIT_SHOT_NONE || rec.len < GUESTMON_SHOT_NAME_BYTES) {
        return;
    }
    for (size_t pos = rec.len; pos >= GUESTMON_SHOT_NAME_BYTES; pos--) {
        const char *cand = rec.ptr + pos - GUESTMON_SHOT_NAME_BYTES;
        if (memcmp(cand, "shot-", 5u) == 0 && memcmp(cand + 21u, ".png", 4u) == 0) {
            memcpy(env->last_shot_name, cand, GUESTMON_SHOT_NAME_BYTES);
            env->last_shot_name[GUESTMON_SHOT_NAME_BYTES] = '\0';
            kit_apply_shot(env);
            return;
        }
    }
}

static qmp_io_rc kit_wrap_connect(void *ctx, core_str_t path) {
    kit_env *env = ctx;
    return qmpsim_connect(&env->peer, path);
}

static qmp_io_rc kit_wrap_send(void *ctx, const void *buf, size_t len, size_t *sent) {
    kit_env *env = ctx;
    if (env->monitor.state == GUESTMON_ST_DOWN) {
        env->send_count_when_down++;
    }
    qmp_io_rc status = qmpsim_send(&env->peer, buf, len, sent);
    if (status == QMP_IO_OK) {
        kit_maybe_write_shot(env);
    }
    return status;
}

static qmp_io_rc kit_wrap_recv(void *ctx, char *out_buf, size_t out_cap, size_t *out_len) {
    kit_env *env = ctx;
    return qmpsim_recv_line(&env->peer, out_buf, out_cap, out_len);
}

static qmp_io_rc kit_wrap_close(void *ctx) {
    kit_env *env = ctx;
    return qmpsim_close(&env->peer);
}

static const qmp_port_ops kit_wrap_ops = {kit_wrap_connect, kit_wrap_send, kit_wrap_recv, kit_wrap_close};

static const qmpsim_step *kit_keep_steps(const qmpsim_step *steps, size_t step_count) {
    if (steps == NULL || step_count == 0u) {
        return NULL;
    }
    testfit_sure(step_count <= KIT_STEPS_CAP);
    memcpy(kit_steps, steps, step_count * sizeof *kit_steps);
    return kit_steps;
}

static void kit_init_peer(const qmpsim_step *steps, size_t step_count) {
    qmpsim_config cfg = {
        .steps = kit_keep_steps(steps, step_count),
        .step_count = step_count,
        .record_buf = guestmon_kit.sim_rec,
        .record_cap = sizeof guestmon_kit.sim_rec,
    };
    testfit_sure(qmpsim_init(&guestmon_kit.peer, &cfg));
}

static void kit_clear_counters(void) {
    memset(&guestmon_kit.host, 0, sizeof guestmon_kit.host);
    memset(&guestmon_kit.loop, 0, sizeof guestmon_kit.loop);
    memset(guestmon_kit.sim_rec, 0, sizeof guestmon_kit.sim_rec);
    memset(guestmon_kit.last_shot_name, 0, sizeof guestmon_kit.last_shot_name);
    guestmon_kit.shot_mode = KIT_SHOT_NONE;
    guestmon_kit.shot_width = 1280u;
    guestmon_kit.shot_folder = (simforeign){.files = simfs_port(&guestmon_kit.shot_fs)};
    guestmon_kit.send_count_when_down = 0u;
    guestmon_kit.max_cmds_in_flight = 0u;
    guestmon_kit.cmds_in_flight = 0u;
}

void guestmon_kit_reset(const qmpsim_step *steps, size_t step_count, uint32_t timeout_ms) {
    kit_clear_counters();
    kit_guard.poisoned = false;
    kit_lock_held = false;
    kit_timeout_cfg = timeout_ms;
    kit_delivery_seq = 0u;
    testfit_sure(simfs_init(&guestmon_kit.event_fs, (simfs_storage){kit_event_mem, sizeof kit_event_mem}, 4u, KIT_EVENT_DATA));
    testfit_sure(simfs_init(&guestmon_kit.blob_fs, (simfs_storage){kit_blob_mem, sizeof kit_blob_mem}, 16u, KIT_BLOB_DATA));
    testfit_sure(simfs_init(&guestmon_kit.shot_fs, (simfs_storage){kit_shot_mem, sizeof kit_shot_mem}, 16u, KIT_SHOT_DATA));
    simclock_init(&guestmon_kit.clock, 1000u);
    simclock_wall_set(&guestmon_kit.clock, 1700000000, 0u);
    simrng_seed(&kit_rng, 42u);
    guestmon_kit_clear_panel();
    kit_init_peer(steps, step_count);
}

void guestmon_kit_set_steps(const qmpsim_step *steps, size_t step_count) {
    guestmon_kit.peer.config.steps = kit_keep_steps(steps, step_count);
    guestmon_kit.peer.config.step_count = step_count;
    guestmon_kit.peer.step_pos = 0u;
}

static evhost_config kit_host_cfg(void) {
    return (evhost_config){
        .application = &kit_app, .files = simfs_port(&guestmon_kit.event_fs),
        .file_name = core_str_from_cstr(kit_file_name), .lock = {&kit_lock_ops, NULL},
        .lock_key = core_str_from_cstr(kit_lock_name), .wall = simclock_wall_port(&guestmon_kit.clock),
        .random = simrng_port(&kit_rng), .outlet = {&guestmon_kit.loop, drvloop_deliver},
        .guard = &kit_guard, .tables = {kit_plan_kinds, KIT_KINDS_CAP, kit_plan_refs, KIT_REFS_CAP,
                                        kit_plan_inst, KIT_INST_CAP},
        .memory = {kit_host_mem, sizeof kit_host_mem}, .scratch = kit_scratch,
        .scratch_bytes = sizeof kit_scratch, .group_bytes = RAWFILE_MIN_GROUP_BYTES,
        .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = 512u,
        .group_steps = 8u, .refusal_limit = 16u, .reserve_bytes = 32u * 512u, .check_states = true,
    };
}

static guestmon_config kit_guestmon_cfg(void) {
    return (guestmon_config){
        .host = &guestmon_kit.host, .mono = simclock_port(&guestmon_kit.clock),
        .port = {&kit_wrap_ops, &guestmon_kit}, .shots = simfs_port(&guestmon_kit.shot_fs),
        .shots_reader = simforeign_port(&guestmon_kit.shot_folder), .shot_width = 1280u, .shot_height = 800u,
        .blob_store = &guestmon_kit.blob_store,
        .kinds = {
            .system = KIT_SYSTEM, .move_kind = KIT_OUT_MOVE, .button_kind = KIT_OUT_BUTTON,
            .key_kind = KIT_OUT_KEY, .shot_kind = KIT_OUT_SHOT, .done_kind = KIT_IN_DONE,
            .shot_done_kind = KIT_IN_SHOT_DONE, .failed_kind = KIT_IN_FAILED, .up_kind = KIT_IN_UP,
            .down_kind = KIT_IN_DOWN, .vm_event_kind = KIT_IN_VM_EVENT, .blob_stored_kind = KIT_IN_BLOB_STORED,
            .release_kind = KIT_OUT_RELEASE,
        },
        .socket_path = core_str_from_cstr(kit_sock_path),
        .shots_dir = core_str_from_cstr(kit_shot_dir),
        .timeout_ms = kit_timeout_cfg,
    };
}

static bool kit_start_drivers(void) {
    blobs_kinds bkinds[1] = {{.system = KIT_SYSTEM, .stored_kind = KIT_IN_BLOB_STORED, .stored_only = true}};
    blobs_config bcfg = {
        .host = &guestmon_kit.host, .files = simfs_port(&guestmon_kit.blob_fs),
        .kinds = bkinds, .kind_count = 1u, .windows = &guestmon_kit.blob_windows,
    };
    guestmon_config gcfg = kit_guestmon_cfg();
    return blobs_init(&guestmon_kit.blob_store, &bcfg) && guestmon_init(&guestmon_kit.monitor, &gcfg);
}

static bool kit_init_loop(void) {
    drv drivers[2] = {guestmon_driver(&guestmon_kit.monitor), blobs_driver(&guestmon_kit.blob_store)};
    drv_binding binds[4] = {
        {KIT_SYSTEM, KIT_OUT_MOVE, 0u, {0}},
        {KIT_SYSTEM, KIT_OUT_BUTTON, 0u, {0}},
        {KIT_SYSTEM, KIT_OUT_KEY, 0u, {0}},
        {KIT_SYSTEM, KIT_OUT_SHOT, 0u, {0}},
    };
    drvloop_config lcfg = {
        .host = &guestmon_kit.host, .mono = simclock_port(&guestmon_kit.clock),
        .drivers = drivers, .driver_count = 2u, .bindings = binds, .binding_count = 4u,
    };
    return drvloop_init(&guestmon_kit.loop, &lcfg);
}

static bool kit_open_host(void) {
    evhost_config hcfg = kit_host_cfg();
    evhost_set_blobs(&guestmon_kit.host, blobs_window, &guestmon_kit.blob_store);
    return evhost_open(&guestmon_kit.host, &hcfg, NULL) == EVHOST_OK;
}

bool guestmon_kit_start(void) {
    if (!kit_start_drivers() || !kit_init_loop()) {
        return false;
    }
    return kit_open_host();
}

bool guestmon_kit_reopen_no_io(void) {
    kit_guard.poisoned = false;
    kit_lock_held = false;
    guestmon_kit_clear_panel();
    kit_init_peer(NULL, 0u);
    memset(&guestmon_kit.host, 0, sizeof guestmon_kit.host);
    memset(&guestmon_kit.loop, 0, sizeof guestmon_kit.loop);
    return guestmon_kit_start();
}

void guestmon_kit_turn(void) {
    testfit_sure(drvloop_turn(&guestmon_kit.loop) != DRVLOOP_ARG);
}

bool guestmon_kit_run(void) {
    for (uint32_t idx = 0u; idx < 32u; idx++) {
        evhost_rc ran = evhost_run(&guestmon_kit.host, NULL);
        if (ran == EVHOST_IDLE) {
            return true;
        }
        if (ran != EVHOST_OK) {
            return false;
        }
    }
    return false;
}

void guestmon_kit_advance(uint64_t millis) {
    simclock_advance(&guestmon_kit.clock, millis);
}

bool guestmon_kit_push_move(uint64_t req_num, uint16_t pos_x, uint16_t pos_y) {
    guestmon_pointer_move req = {.request_num = req_num, .pos_x = pos_x, .pos_y = pos_y, .reserved = {0}};
    evhost_input input = {KIT_SYSTEM, KIT_ASK_MOVE, sizeof req, &req};
    return evhost_push(&guestmon_kit.host, &input) == EVHOST_OK;
}

bool guestmon_kit_push_button(uint64_t req_num, uint8_t button, uint8_t pressed) {
    guestmon_button req = {.request_num = req_num, .button = button, .pressed = pressed, .reserved = {0}};
    evhost_input input = {KIT_SYSTEM, KIT_ASK_BUTTON, sizeof req, &req};
    return evhost_push(&guestmon_kit.host, &input) == EVHOST_OK;
}

bool guestmon_kit_push_key(uint64_t req_num, uint16_t key_code, uint8_t pressed) {
    guestmon_key req = {.request_num = req_num, .key_code = key_code, .pressed = pressed, .reserved = {0}};
    evhost_input input = {KIT_SYSTEM, KIT_ASK_KEY, sizeof req, &req};
    return evhost_push(&guestmon_kit.host, &input) == EVHOST_OK;
}

bool guestmon_kit_push_shot(uint64_t req_num) {
    guestmon_screendump req = {.request_num = req_num};
    evhost_input input = {KIT_SYSTEM, KIT_ASK_SHOT, sizeof req, &req};
    return evhost_push(&guestmon_kit.host, &input) == EVHOST_OK;
}

bool guestmon_kit_deliver_raw(uint16_t kind, const void *payload, uint32_t len, bool again) {
    drv port = guestmon_driver(&guestmon_kit.monitor);
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = KIT_SYSTEM;
    delivery.again = again;
    kit_delivery_seq++;
    delivery.head = (ev_head){.len = len, .kind = kind, .seq = kit_delivery_seq};
    delivery.payload = payload;
    return port.ops->take(port.self, &delivery);
}

void guestmon_kit_write_shot(const char *name, const unsigned char *bytes, size_t len) {
    ports_kfs_t shots = simfs_port(&guestmon_kit.shot_fs);
    (void)shots.ops->replace(shots.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, len}, 0600u);
}

bool guestmon_kit_shot_exists(const char *name) {
    ports_kfs_t shots = simfs_port(&guestmon_kit.shot_fs);
    size_t size = 0u;
    ports_kfs_err_t status = shots.ops->read_all(shots.ctx, core_str_from_cstr(name), (ports_room_t){NULL, 0u}, &size);
    return status == PORTS_KFS_OK || status == PORTS_KFS_E_TOO_BIG;
}

bool guestmon_kit_blob_exists(const unsigned char *hash, uint32_t *out_len) {
    return blobs_window(&guestmon_kit.blob_store, hash, out_len) != NULL;
}

void guestmon_kit_clear_recorded(void) {
    guestmon_kit.peer.record_len = 0u;
    guestmon_kit.peer.record_overflow = false;
}

core_str_t guestmon_kit_recorded(void) {
    return qmpsim_recorded(&guestmon_kit.peer);
}
