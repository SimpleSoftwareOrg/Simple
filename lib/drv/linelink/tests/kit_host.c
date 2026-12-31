#include <string.h>

#include "lib/drv/linelink/tests/kit.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum { DISK_BYTES = 4 * 1024 * 1024, MEMORY_BYTES = 512 * 1024, PLAN_ROWS = 32, BLOCK_BYTES = 512, RUNS_MOST = 1000 };

kit_world linelink_kit;

static _Alignas(16) unsigned char disk[DISK_BYTES + 64 * 1024];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[64];
static _Alignas(8) unsigned char ask_bytes[LINELINK_EVENT_BYTES];
static evplan_kind plan_kinds[PLAN_ROWS];
static evplan_ref plan_refs[PLAN_ROWS];
static evplan_instance plan_instances[4];
static rawfile_guard guard;
static simrng_t random_source;
static bool locked;

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (locked) return PORTS_LOCK_E_BUSY;
    locked = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    locked = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return locked;
}

static const ports_lock_ops_t lock_ops = {lock_acquire, lock_release, lock_held};

static bool open_host(void) {
    const evhost_config config = {
        .application = &linelink_kit_app, .files = simfs_port(&linelink_kit.files), .file_name = core_str_from_cstr("events"),
        .lock = {&lock_ops, NULL}, .lock_key = core_str_from_cstr("events.lock"),
        .wall = simclock_wall_port(&linelink_kit.clock), .random = simrng_port(&random_source),
        .outlet = {&linelink_kit.loop, drvloop_deliver}, .guard = &guard,
        .tables = {plan_kinds, PLAN_ROWS, plan_refs, PLAN_ROWS, plan_instances, 4},
        .memory = {memory, sizeof memory}, .scratch = scratch, .scratch_bytes = sizeof scratch,
        .group_bytes = RAWFILE_MIN_GROUP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = BLOCK_BYTES,
        .group_steps = 8, .refusal_limit = 16, .reserve_bytes = 256 * BLOCK_BYTES, .check_states = false,
    };
    return evhost_open(&linelink_kit.host, &config, NULL) == EVHOST_OK;
}

linelink_config linelink_kit_config(void) {
    return (linelink_config){
        .host = &linelink_kit.host, .clock = simclock_port(&linelink_kit.clock), .sys = hostsim_unix_table(),
        .sys_ctx = &linelink_kit.net, .path = "/run/sim/line.sock",
        .kinds = {.system = 0, .opened = KIT_OPENED, .came = KIT_IN, .closed = KIT_CLOSED,
                  .taken = KIT_TAKEN, .refused = KIT_REFUSED},
    };
}

static bool start_loop(void) {
    const drv driver = linelink_driver(&linelink_kit.link);
    const drvloop_config config = {.host = &linelink_kit.host, .mono = simclock_port(&linelink_kit.clock), .drivers = &driver,
                                   .driver_count = 1};
    return drvloop_init(&linelink_kit.loop, &config);
}

bool linelink_kit_start(void) {
    const linelink_config config = linelink_kit_config();
    linelink_kit_app_reset();
    memset(&linelink_kit.host, 0, sizeof linelink_kit.host);
    return linelink_init(&linelink_kit.link, &config) && start_loop() && open_host();
}

void linelink_kit_reset(void) {
    guard.poisoned = false;
    locked = false;
    testfit_sure(simfs_init(&linelink_kit.files, (simfs_storage){disk, sizeof disk}, 4, DISK_BYTES));
    simclock_init(&linelink_kit.clock, KIT_START_MS);
    simclock_wall_set(&linelink_kit.clock, 1700000000, 0);
    simrng_seed(&random_source, 42);
    hostsim_unix_init_clock(&linelink_kit.net, &linelink_kit.clock);
}

void linelink_kit_crash(void) {
    hostsim_unix_crash(&linelink_kit.net);
    guard.poisoned = false;
    locked = false;
}

bool linelink_kit_turn(void) {
    return drvloop_turn(&linelink_kit.loop) == DRVLOOP_OK;
}

bool linelink_kit_turns(uint32_t count, uint32_t each_ms) {
    for (uint32_t index = 0; index < count; index++) {
        if (!linelink_kit_turn()) return false;
        simclock_advance(&linelink_kit.clock, each_ms);
    }
    return true;
}

void linelink_kit_link_only(void) {
    const drv port = linelink_driver(&linelink_kit.link);
    const drv_turn turn = {.accept = true};
    port.ops->turn(port.self, &turn);
}

bool linelink_kit_host_only(void) {
    evhost_rc said = EVHOST_OK;
    for (uint32_t index = 0; index < RUNS_MOST && said == EVHOST_OK; index++) said = evhost_run(&linelink_kit.host, NULL);
    return said == EVHOST_IDLE;
}

bool linelink_kit_ask(uint32_t connection, uint64_t number, uint32_t length) {
    const line_text head = {.number = number, .connection = connection, .length = length};
    const evhost_input input = {.system = 0, .kind = KIT_ASK, .len = LINE_TEXT_BYTES + length, .payload = ask_bytes};
    if (length > LINE_TEXT_MOST) return false;
    memcpy(ask_bytes, &head, sizeof head);
    for (uint32_t index = 0; index < length; index++) {
        ask_bytes[sizeof head + index] = linelink_kit_byte(KIT_FROM_MAIN, number, index);
    }
    return evhost_push(&linelink_kit.host, &input) == EVHOST_OK && linelink_kit_host_only();
}
