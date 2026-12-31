#include "lib/sim/guardhost/tests/guardhost.h"

#include <string.h>

#include "lib/base/core/str.h"
#include "lib/drv/clock/drvclock.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum { FILES = 4, DATA_BYTES = 1048576, STORAGE_BYTES = DATA_BYTES + 65536, BLOCK_BYTES = 512, GROUP_STEPS = 8, SECOND_MS = 1000,
       WALL_SECONDS = 1767225600, SEED = 11 };

static _Alignas(16) unsigned char storage[STORAGE_BYTES];
static simfs_t files;
static simclock_t time_now;
static simrng_t numbers;
static rawfile_guard guard;
static guardhost_room room;
static evhost host;
static drvclock clock_driver;
static bool lock_taken;

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_taken) return PORTS_LOCK_E_BUSY;
    lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

ports_kfs_t guardhost_files(void) {
    return simfs_port(&files);
}

evplan_tables guardhost_tables(guardhost_room *place) {
    return (evplan_tables){place->kinds,     GUARDHOST_KINDS,    place->refs, GUARDHOST_REFS,
                           place->instances, GUARDHOST_INSTANCES};
}

bool guardhost_new(void) {
    if (!simfs_init(&files, (simfs_storage){storage, sizeof storage}, FILES, DATA_BYTES)) return false;
    simclock_init(&time_now, 1);
    simclock_wall_set(&time_now, WALL_SECONDS, 0);
    simrng_seed(&numbers, SEED);
    guardhost_refuse_ticks(false);
    return guardhost_open();
}

static bool driver_ready(drv *port) {
    static const drvclock_binding binding = {.system = 0, .tick_kind = GUARDHOST_TICK, .wake_kind = GUARDHOST_WAKE};
    const drvclock_config config = {.host = &host, .mono = simclock_port(&time_now), .bindings = &binding, .binding_count = 1};
    if (!drvclock_init(&clock_driver, &config)) return false;
    *port = drvclock_driver(&clock_driver);
    return true;
}

static bool guardhost_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    drv port = drvclock_driver(&clock_driver);
    return port.ops->take(outlet->context, delivery);
}

bool guardhost_open(void) {
    static evhost_config config;
    drv port;
    evhost_close(&host);
    memset(&host, 0, sizeof host);
    memset(&guardhost_guard, 0, sizeof guardhost_guard);
    if (!driver_ready(&port)) return false;
    config = (evhost_config){
        .application = &guardhost_application, .files = guardhost_files(), .file_name = core_str_from_cstr("events"),
        .lock = {.ops = &lock_ops}, .lock_key = core_str_from_cstr("events.lock"), .wall = simclock_wall_port(&time_now),
        .random = simrng_port(&numbers), .outlet = {.context = port.self, .deliver = guardhost_deliver}, .guard = &guard,
        .tables = guardhost_tables(&room), .memory = {.bytes = room.memory, .size = sizeof room.memory},
        .scratch = room.scratch, .scratch_bytes = sizeof room.scratch, .group_bytes = GUARDHOST_GROUP_BYTES,
        .window_bytes = GUARDHOST_WINDOW_BYTES, .block_bytes = BLOCK_BYTES, .group_steps = GROUP_STEPS,
        .refusal_limit = GUARDHOST_REFUSAL_LIMIT, .check_states = true};
    config.reserve_bytes = evhost_drain_bytes(&config);
    return evhost_open(&host, &config, NULL) == EVHOST_OK;
}

bool guardhost_is_open(void) {
    return evhost_is_open(&host);
}

bool guardhost_ask_push(void) {
    static const guardhost_ask ask = {.number = 1};
    const evhost_input input = {.system = 0, .kind = GUARDHOST_ASK, .len = sizeof ask, .payload = &ask};
    return evhost_push(&host, &input) == EVHOST_OK;
}

evhost_rc guardhost_drain(void) {
    evhost_rc result = EVHOST_OK;
    while (result == EVHOST_OK) result = evhost_run(&host, NULL);
    return result;
}

evhost_rc guardhost_seconds(uint32_t count) {
    const drv port = drvclock_driver(&clock_driver);
    const drv_turn turn = {.accept = true};
    evhost_rc result = EVHOST_IDLE;
    for (uint32_t second = 0; second < count && result == EVHOST_IDLE; second++) {
        port.ops->turn(port.self, &turn);
        result = guardhost_drain();
        simclock_advance(&time_now, SECOND_MS);
    }
    return result;
}
