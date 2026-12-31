#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/proc/tests/kit.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_EVENT_DATA = 16 * 1024 * 1024,
    KIT_BLOB_DATA = 4 * 1024 * 1024,
    KIT_MEM_BYTES = 8 * 1024 * 1024,
    KIT_GROUP_BYTES = 1024 * 1024,
    KIT_KINDS_CAP = 32,
    KIT_REFS_CAP = 32,
    KIT_INST_CAP = 4,
    KIT_START_MS = 1000,
    KIT_HANG_CPU_MS = 2000,
    KIT_HANG_NPROC = 16,
    KIT_FIRST_SEQ = 1000
};

kit_env procd_kit;

static _Alignas(16) unsigned char kit_event_mem[KIT_EVENT_DATA + 64 * 1024];
static _Alignas(16) unsigned char kit_blob_mem[KIT_BLOB_DATA + 64 * 1024];
static _Alignas(8) unsigned char kit_host_mem[KIT_MEM_BYTES];
static _Alignas(8) unsigned char kit_scratch[64];
static evplan_kind kit_plan_kinds[KIT_KINDS_CAP];
static evplan_ref kit_plan_refs[KIT_REFS_CAP];
static evplan_instance kit_plan_inst[KIT_INST_CAP];
static rawfile_guard kit_guard;
static simrng_t kit_rng;
static unsigned char kit_flood_bytes[65536];
static unsigned char kit_file_copy[KIT_EVENT_DATA];
static bool kit_lock_held;

static const char kit_file_name[] = "events";
static const char kit_lock_name[] = "events.lock";

static ports_lock_err_t kit_lock_acquire(void *ctx, core_str_t key, uint64_t deadline) {
    (void)ctx;
    (void)key;
    (void)deadline;
    if (kit_lock_held) return PORTS_LOCK_E_BUSY;
    kit_lock_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t kit_lock_release(void *ctx) {
    (void)ctx;
    if (!kit_lock_held) return PORTS_LOCK_E_NOT_HELD;
    kit_lock_held = false;
    return PORTS_LOCK_OK;
}

static bool kit_lock_is_held(void *ctx) {
    (void)ctx;
    return kit_lock_held;
}

static const ports_lock_ops_t kit_lock_ops = {kit_lock_acquire, kit_lock_release, kit_lock_is_held};

static const procd_template kit_run_args[] = {{"--run=", NULL, PROCD_SLOT_UINT, PROCD_FROM_RUN_ID, {0}}};
static const procd_template kit_wait_args[] = {{"--wait=", NULL, PROCD_SLOT_UINT, PROCD_FROM_REQUEST, {0}}};
static const char *const kit_echo_env[] = {"LANG=C"};

static const procd_program kit_rows[] = {
    {.name = "echo", .path = "/sim/bin/echo", .templates = kit_run_args, .environment = kit_echo_env,
     .template_count = 1u, .env_count = 1u},
    {.name = "hang", .path = "/sim/bin/hang", .templates = kit_wait_args, .template_count = 1u,
     .nproc_limit = KIT_HANG_NPROC, .cpu_default_ms = KIT_HANG_CPU_MS, .mem_default_bytes = 1073741824u,
     .untrusted = true},
    {.name = "stubborn", .path = "/sim/bin/stubborn", .templates = kit_wait_args, .template_count = 1u},
    {.name = "missing", .path = "/sim/bin/missing"},
    {.name = "flood", .path = "/sim/bin/flood"},
    {.name = "marker", .path = "/sim/bin/marker"},
    {.name = "chatty", .path = "/sim/bin/chatty"},
    {.name = "escape", .path = "/sim/bin/escape"},
    {.name = "sticky", .path = "/sim/bin/sticky"},
    {.name = "stuck", .path = "/sim/bin/stuck"},
};

static const simproc_chunk kit_hello[] = {{0u, "hello\n", 6u, PPROC_STDOUT}};
static const simproc_chunk kit_flood[] = {
    {0u, kit_flood_bytes, 65536u, PPROC_STDOUT}, {0u, kit_flood_bytes, 65536u, PPROC_STDOUT},
    {0u, kit_flood_bytes, 65536u, PPROC_STDOUT}, {0u, kit_flood_bytes, 65536u, PPROC_STDOUT},
    {0u, kit_flood_bytes, 65536u, PPROC_STDOUT}, {0u, kit_flood_bytes, 65536u, PPROC_STDOUT},
};
static const simproc_chunk kit_marker[] = {{0u, "MARKER-1f2e3d\n", 14u, PPROC_STDOUT}, {0u, "warn\n", 5u, PPROC_STDERR}};
static const simproc_chunk kit_chatty[] = {{0u, "line\n", 5u, PPROC_STDOUT}};

static const simproc_program kit_scripts[] = {
    {.path = "/sim/bin/echo", .chunks = kit_hello, .chunk_count = 1u, .end = SIMPROC_EXITS, .user_us = 1500u,
     .system_us = 2500u, .rss_bytes = 4096u},
    {.path = "/sim/bin/hang", .end = SIMPROC_HANGS},
    {.path = "/sim/bin/stubborn", .end = SIMPROC_HANGS, .ignores_term = true},
    {.path = "/sim/bin/flood", .chunks = kit_flood, .chunk_count = 6u, .end = SIMPROC_EXITS},
    {.path = "/sim/bin/marker", .chunks = kit_marker, .chunk_count = 2u, .end = SIMPROC_EXITS},
    {.path = "/sim/bin/chatty", .chunks = kit_chatty, .chunk_count = 1u, .end = SIMPROC_HANGS},
    {.path = "/sim/bin/escape", .end = SIMPROC_HANGS, .leaves_orphan = true},
    {.path = "/sim/bin/sticky", .end = SIMPROC_HANGS, .ignores_term = true, .leaves_orphan = true},
    {.path = "/sim/bin/stuck", .end = SIMPROC_HANGS, .leaves_orphan = true, .orphan_stuck = true},
};
_Static_assert(sizeof kit_scripts / sizeof kit_scripts[0] <= SIMPROC_PROGRAMS, "a script past the table's end is refused and lost");

static int64_t kit_open_dir(void *ctx, const char *handle, size_t len) {
    kit_env *env = ctx;
    (void)handle;
    (void)len;
    env->opens++;
    return KIT_CWD_FD;
}

static void kit_close_dir(void *ctx, int64_t descriptor) {
    kit_env *env = ctx;
    (void)descriptor;
    env->closes++;
}

void procd_kit_reset(void) {
    memset(&procd_kit, 0, sizeof procd_kit);
    kit_guard.poisoned = false;
    kit_lock_held = false;
    testfit_sure(simfs_init(&procd_kit.event_fs, (simfs_storage){kit_event_mem, sizeof kit_event_mem}, 4u, KIT_EVENT_DATA));
    testfit_sure(simfs_init(&procd_kit.blob_fs, (simfs_storage){kit_blob_mem, sizeof kit_blob_mem}, 64u, KIT_BLOB_DATA));
    simclock_init(&procd_kit.clock, KIT_START_MS);
    simclock_wall_set(&procd_kit.clock, 1700000000, 0u);
    simrng_seed(&kit_rng, 42u);
    testfit_sure(simproc_init(&procd_kit.world, simclock_port(&procd_kit.clock), 0u));
    for (size_t index = 0; index < sizeof kit_scripts / sizeof kit_scripts[0]; index++) {
        testfit_sure(simproc_program_add(&procd_kit.world, &kit_scripts[index]));
    }
    memset(kit_flood_bytes, 'x', sizeof kit_flood_bytes);
    procd_kit.delivery_seq = KIT_FIRST_SEQ;
    procd_kit_clear_lab();
}

static uint64_t kit_drain_bytes(void) {
    const ev_system *system = kit_app.systems[0];
    return (uint64_t)system->inbox_inputs * system->step_bytes;
}

static evhost_config kit_host_cfg(void) {
    return (evhost_config){
        .application = &kit_app, .files = simfs_port(&procd_kit.event_fs),
        .file_name = core_str_from_cstr(kit_file_name), .lock = {&kit_lock_ops, NULL},
        .lock_key = core_str_from_cstr(kit_lock_name), .wall = simclock_wall_port(&procd_kit.clock),
        .random = simrng_port(&kit_rng), .outlet = {&procd_kit.loop, drvloop_deliver},
        .guard = &kit_guard, .tables = {kit_plan_kinds, KIT_KINDS_CAP, kit_plan_refs, KIT_REFS_CAP,
                                        kit_plan_inst, KIT_INST_CAP},
        .memory = {kit_host_mem, sizeof kit_host_mem}, .scratch = kit_scratch,
        .scratch_bytes = sizeof kit_scratch, .group_bytes = KIT_GROUP_BYTES,
        .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = 512u,
        .group_steps = 8u, .refusal_limit = 16u, .reserve_bytes = kit_drain_bytes(), .check_states = true,
    };
}

static const procd_dirs_ops kit_dirs_ops = {kit_open_dir, kit_close_dir};
static const procd_scan_ops kit_scan_ops = {simproc_scan};

static procd_config kit_procd_cfg(void) {
    return (procd_config){
        .host = &procd_kit.host, .mono = simclock_port(&procd_kit.clock), .sys = simproc_table(),
        .sys_ctx = &procd_kit.world, .dirs = {&kit_dirs_ops, &procd_kit},
        .store = &procd_kit.store, .programs = kit_rows, .work_root = "/work",
        .kinds = {.system = KIT_SYSTEM, .start_wanted = KIT_OUT_START, .kill_wanted = KIT_OUT_KILL,
                  .started = KIT_IN_STARTED, .exited = KIT_IN_EXITED, .killed = KIT_IN_KILLED,
                  .timed_out = KIT_IN_TIMED_OUT, .unknown = KIT_IN_UNKNOWN, .start_refused = KIT_IN_REFUSED,
                  .output_stored = KIT_IN_OUTPUT, .blob_stored = KIT_IN_BLOB_STORED},
        .program_count = sizeof kit_rows / sizeof kit_rows[0], .run_limit = procd_kit.run_limit,
        .instance = procd_kit.instance, .scan = &kit_scan_ops,
    };
}

static bool kit_init_loop(void) {
    drv drivers[2] = {procd_driver(&procd_kit.driver), blobs_driver(&procd_kit.store)};
    drv_binding binds[2] = {{KIT_SYSTEM, KIT_OUT_START, 0u, {0}}, {KIT_SYSTEM, KIT_OUT_KILL, 0u, {0}}};
    drvloop_config lcfg = {.host = &procd_kit.host, .mono = simclock_port(&procd_kit.clock), .drivers = drivers,
                           .driver_count = 2u, .bindings = binds, .binding_count = 2u};
    return drvloop_init(&procd_kit.loop, &lcfg);
}

static bool kit_start_blobs(void) {
    static const blobs_kinds rows[1] = {{.system = KIT_SYSTEM, .stored_kind = KIT_IN_BLOB_STORED, .stored_only = true}};
    blobs_config config = {.host = &procd_kit.host, .files = simfs_port(&procd_kit.blob_fs), .kinds = rows,
                           .kind_count = 1u, .windows = &procd_kit.windows};
    return blobs_init(&procd_kit.store, &config);
}

static bool kit_open_host(void) {
    static evhost_config hcfg;
    hcfg = kit_host_cfg();
    evhost_set_blobs(&procd_kit.host, blobs_window, &procd_kit.store);
    return evhost_open(&procd_kit.host, &hcfg, NULL) == EVHOST_OK;
}

static bool kit_start_driver(void) {
    procd_config pcfg = kit_procd_cfg();
    return procd_init(&procd_kit.driver, &pcfg) && kit_init_loop();
}

bool procd_kit_start(void) {
    if (!kit_start_blobs() || !kit_start_driver()) return false;
    return kit_open_host();
}

bool procd_kit_ready(void) {
    procd_kit_reset();
    return procd_kit_start();
}

static const char kit_instance_key[] = "kitkey01";

bool procd_kit_ready_keyed(void) {
    procd_kit_reset();
    procd_kit.instance = kit_instance_key;
    return procd_kit_start();
}

bool procd_kit_reopen(void) {
    kit_guard.poisoned = false;
    kit_lock_held = false;
    procd_kit_clear_lab();
    simproc_parent_died(&procd_kit.world);
    memset(&procd_kit.host, 0, sizeof procd_kit.host);
    memset(&procd_kit.loop, 0, sizeof procd_kit.loop);
    return procd_kit_start();
}

drvloop_rc procd_kit_turns(uint32_t count) {
    drvloop_rc result = DRVLOOP_OK;
    for (uint32_t round = 0; round < count; round++) result = drvloop_turn(&procd_kit.loop);
    return result;
}

void procd_kit_advance(uint64_t millis) {
    simclock_advance(&procd_kit.clock, millis);
}

bool procd_kit_ask(uint64_t run_id, uint8_t choice, uint32_t wall_limit_ms) {
    kit_ask ask = {.starts = evhost_starts(&procd_kit.host), .run_id = run_id, .wall_limit_ms = wall_limit_ms,
                   .choice = choice};
    evhost_input input = {KIT_SYSTEM, KIT_ASK_START, sizeof ask, &ask};
    return evhost_push(&procd_kit.host, &input) == EVHOST_OK;
}

bool procd_kit_started(uint64_t run_id, uint8_t choice, uint32_t wall_limit_ms) {
    if (!procd_kit_ask(run_id, choice, wall_limit_ms)) return false;
    if (procd_kit_turns(KIT_CYCLE_TURNS) != DRVLOOP_OK) return false;
    return procd_kit_find(KIT_IN_STARTED, run_id) != NULL;
}

bool procd_kit_kill(uint64_t run_id, uint32_t grace_ms) {
    proc_kill_wanted ask = {.starts = evhost_starts(&procd_kit.host), .run_id = run_id, .grace_ms = grace_ms,
                            .reason = PROC_KILL_CANCEL};
    evhost_input input = {KIT_SYSTEM, KIT_ASK_KILL, sizeof ask, &ask};
    return evhost_push(&procd_kit.host, &input) == EVHOST_OK;
}

uint64_t procd_kit_deliver(uint16_t kind, const void *payload, uint32_t len, bool again) {
    drv port = procd_driver(&procd_kit.driver);
    evhost_delivery delivery = {.system = KIT_SYSTEM, .again = again};
    procd_kit.delivery_seq++;
    delivery.head = (ev_head){.len = len, .kind = kind, .seq = procd_kit.delivery_seq};
    delivery.payload = payload;
    return port.ops->take(port.self, &delivery) ? procd_kit.delivery_seq : 0u;
}

static bool kit_contains(const unsigned char *hay, size_t hay_len, const void *needle, size_t len) {
    for (size_t start = 0; len > 0u && start + len <= hay_len; start++) {
        if (memcmp(hay + start, needle, len) == 0) return true;
    }
    return false;
}

bool procd_kit_log_holds(const void *needle, size_t len) {
    ports_kfs_t files = simfs_port(&procd_kit.event_fs);
    size_t size = 0;
    core_str_t name = core_str_from_cstr(kit_file_name);
    if (files.ops->read_all(files.ctx, name, (ports_room_t){kit_file_copy, sizeof kit_file_copy}, &size) != PORTS_KFS_OK) return true;
    return kit_contains(kit_file_copy, size, needle, len);
}

bool procd_kit_blob_holds(const unsigned char *hash, uint32_t length, const void *needle, size_t len) {
    uint32_t bytes = 0;
    const unsigned char *window = blobs_window(&procd_kit.store, hash, &bytes);
    return window != NULL && bytes == length && kit_contains(window, bytes, needle, len);
}

bool procd_kit_outputs_readable(uint32_t *named) {
    const kit_lab_state *lab = procd_kit_state();
    *named = 0;
    for (uint32_t index = 0; index < lab->count; index++) {
        proc_output_stored record;
        uint32_t bytes = 0;
        if (lab->events[index].kind != KIT_IN_OUTPUT) continue;
        memcpy(&record, lab->events[index].payload, sizeof record);
        if (blobs_window(&procd_kit.store, record.hash, &bytes) == NULL || bytes != record.length) return false;
        (*named)++;
    }
    return true;
}
