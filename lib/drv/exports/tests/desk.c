#include "lib/drv/exports/tests/desk.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/exports/src/exports_internal.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    EVENT_FILES = 4,
    EVENT_DATA_BYTES = 2 * 1024 * 1024,
    EVENT_STORAGE_BYTES = EVENT_DATA_BYTES + 64 * 1024,
    EXPORT_DATA_BYTES = 8 * 1024 * 1024,
    EXPORT_STORAGE_BYTES = EXPORT_DATA_BYTES + 64 * 1024,
    MEMORY_BYTES = 1024 * 1024,
    TABLE_KINDS = 16,
    TABLE_REFS = 16,
    TABLE_INSTANCES = 2,
    SCRATCH_BYTES = 64,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 16,
    RESERVE_BYTES = DESK_INBOX * DESK_STEP_BYTES,
    BLOCK_BYTES = 512,
    ROUNDS = 64,
    RANDOM_SEED = 11,
    CLOCK_START_MS = 5000,
    WALL_SECONDS = 1800000000
};

bool desk_stopped;
evhost desk_host;
simfs_t desk_files;
media_store desk_store;
exports desk_driver;

static _Alignas(16) unsigned char event_storage[EVENT_STORAGE_BYTES];
static _Alignas(16) unsigned char export_storage[EXPORT_STORAGE_BYTES];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
static evplan_kind table_kinds[TABLE_KINDS];
static evplan_ref table_refs[TABLE_REFS];
static evplan_instance table_instances[TABLE_INSTANCES];
static simfs_t event_files;
static simclock_t desk_clock;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static uint64_t delivered;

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

static bool outlet_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    return !desk_stopped && exports_take(&desk_driver, delivery);
}

static const evplan_tables host_tables = {table_kinds, TABLE_KINDS, table_refs, TABLE_REFS, table_instances, TABLE_INSTANCES};

static evhost_config host_config(void) {
    return (evhost_config){.application = &desk_application,
                           .files = simfs_port(&event_files),
                           .file_name = {.ptr = "events", .len = 6}, .lock = {.ops = &lock_ops},
                           .lock_key = {.ptr = "lock", .len = 4}, .guard = &guard,
                           .wall = simclock_wall_port(&desk_clock),
                           .random = simrng_port(&rng),
                           .outlet = {.deliver = outlet_deliver},
                           .tables = host_tables,
                           .memory = {.bytes = memory, .size = sizeof memory},
                           .scratch = scratch, .scratch_bytes = sizeof scratch,
                           .group_bytes = DESK_STEP_BYTES,
                           .window_bytes = RAWFILE_MIN_WINDOW_BYTES,
                           .block_bytes = BLOCK_BYTES,
                           .group_steps = GROUP_STEPS,
                           .refusal_limit = REFUSAL_LIMIT,
                           .reserve_bytes = RESERVE_BYTES,
                           .check_states = true};
}

static void process_gone(void) {
    memset(memory, 0, sizeof memory);
    memset(&desk_host, 0, sizeof desk_host);
    memset(&desk, 0, sizeof desk);
    memset(&desk_driver, 0, sizeof desk_driver);
    memset(&desk_store, 0, sizeof desk_store);
    guard.poisoned = false;
    lock_taken = false;
    desk_stopped = false;
}

void desk_reset(void) {
    testfit_sure(simfs_init(&event_files, (simfs_storage){event_storage, sizeof event_storage}, EVENT_FILES, EVENT_DATA_BYTES));
    testfit_sure(simfs_init(&desk_files, (simfs_storage){export_storage, sizeof export_storage}, DESK_FILES, EXPORT_DATA_BYTES));
    simclock_init(&desk_clock, CLOCK_START_MS);
    simclock_wall_set(&desk_clock, WALL_SECONDS, 0);
    simrng_seed(&rng, RANDOM_SEED);
    desk_source_reset();
    delivered = 0;
    process_gone();
}

exports_config desk_config(void) {
    exports_config config = {.host = &desk_host, .store = &desk_store, .mono = simclock_port(&desk_clock), .source = desk_source()};
    config.kinds = (exports_kinds){.system = 0, .write_kind = KIND_WRITE, .written_kind = KIND_WRITTEN, .drop_kind = KIND_DROP};
    return config;
}

media_store_config desk_store_config(void) {
    return (media_store_config){.files = simfs_port(&desk_files), .reserve_bytes = desk_floor, .cap_bytes = desk_cap,
                                .part_bytes = EXPORT_BYTES_LIMIT};
}

static bool files_live(void) {
    uint64_t free_bytes = 0;
    return simfs_free_bytes(&desk_files, &free_bytes) == PORTS_KFS_OK;
}

bool desk_start(void) {
    media_store_config storing = desk_store_config();
    exports_config config = desk_config();
    evhost_config hosting = host_config();
    testfit_sure(media_store_init(&desk_store, &storing) == files_live());
    if (!exports_init(&desk_driver, &config)) return false;
    return evhost_open(&desk_host, &hosting, NULL) == EVHOST_OK;
}

bool desk_restart(void) {
    testfit_sure(simfs_revive(&desk_files));
    testfit_sure(simfs_revive(&event_files));
    process_gone();
    return desk_start();
}

bool desk_run(void) {
    for (uint32_t round = 0; round < ROUNDS; round++) {
        evhost_rc ran = evhost_run(&desk_host, NULL);
        if (ran == EVHOST_IDLE) return true;
        if (ran != EVHOST_OK) return false;
    }
    return false;
}

void desk_wait(uint64_t millis) {
    simclock_advance(&desk_clock, millis);
}

void desk_turn(bool low_space) {
    drv port = exports_driver(&desk_driver);
    drv_turn turn = {.starts = evhost_starts(&desk_host), .accept = true, .low_space = low_space};
    port.ops->turn(port.self, &turn);
}

bool desk_push(const desk_ask *ask) {
    evhost_input input = {.system = 0, .kind = KIND_ASK, .len = sizeof *ask, .payload = ask};
    return evhost_push(&desk_host, &input) == EVHOST_OK;
}

bool desk_export(uint64_t stream, uint32_t case_id) {
    desk_ask ask = {.starts = evhost_starts(&desk_host), .stream = stream, .case_id = case_id};
    return desk_push(&ask) && desk_run();
}

bool desk_erase(const uint8_t *hash) {
    desk_ask ask = {.starts = evhost_starts(&desk_host), .erase = 1};
    memcpy(ask.hash, hash, sizeof ask.hash);
    return desk_push(&ask) && desk_run();
}

bool desk_deliver(const desk_parcel *parcel) {
    drv port = exports_driver(&desk_driver);
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    delivered++;
    delivery.system = parcel->system;
    delivery.again = parcel->again;
    delivery.head = (ev_head){.len = parcel->len, .kind = parcel->kind, .seq = delivered, .time_us = 0};
    delivery.payload = parcel->payload;
    return port.ops->take(port.self, &delivery);
}

bool desk_write(uint64_t stream) {
    export_write write = {.starts = evhost_starts(&desk_host), .stream = stream, .case_id = DESK_CASE, .editor = DESK_EDITOR};
    desk_parcel parcel = {.kind = KIND_WRITE, .payload = (const unsigned char *)&write, .len = sizeof write};
    return desk_deliver(&parcel);
}

uint32_t desk_queued(void) {
    return evinbox_count(&desk_host.inboxes[0]);
}
