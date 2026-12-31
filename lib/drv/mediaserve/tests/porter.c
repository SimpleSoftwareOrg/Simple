#include "lib/drv/mediaserve/tests/porter.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    EVENT_FILES = 4,
    EVENT_DATA_BYTES = 4 * 1024 * 1024,
    EVENT_STORAGE_BYTES = EVENT_DATA_BYTES + 64 * 1024,
    EXPORT_FILES = 8,
    EXPORT_DATA_BYTES = 1024 * 1024,
    EXPORT_STORAGE_BYTES = EXPORT_DATA_BYTES + 64 * 1024,
    MEMORY_BYTES = 1024 * 1024,
    TABLE_KINDS = 24,
    TABLE_REFS = 24,
    TABLE_INSTANCES = 2,
    SCRATCH_BYTES = 64,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 16,
    RESERVE_BYTES = PORTER_INBOX * PORTER_STEP_BYTES,
    BLOCK_BYTES = 512,
    ROUNDS = 64,
    RANDOM_SEED = 11,
    CLOCK_START_MS = 5000,
    SEEDS = 7
};

evhost porter_host;
mserve porter_driver;
bool porter_wall_known;
bool porter_uploads;
porter_mood porter_mind;
upload_hash porter_used;
upload_hash porter_erased;

static _Alignas(16) unsigned char event_storage[EVENT_STORAGE_BYTES];
static _Alignas(16) unsigned char export_storage[EXPORT_STORAGE_BYTES];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
static evplan_kind table_kinds[TABLE_KINDS];
static evplan_ref table_refs[TABLE_REFS];
static evplan_instance table_instances[TABLE_INSTANCES];
static simfs_t event_files;
static simfs_t export_files;
static media_store exports;
static plis_t listener;
static simclock_t ticks;
static simrng_t rng;
static rawfile_guard guard;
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

static ports_wall_err_t wall_now(void *context, ports_wall_time_t *out) {
    (void)context;
    if (!porter_wall_known) return PORTS_WALL_E_UNSYNCED;
    return simclock_wall_now(&ticks, out);
}

static const ports_wall_ops_t wall_ops = {.now_utc = wall_now};

static const signin_store *keys_of(void *context) {
    (void)context;
    return mediakit_keys();
}

static bool outlet_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    return mserve_take(&porter_driver, delivery);
}

static evhost_config host_config(void) {
    return (evhost_config){.application = &porter_application,
                           .files = simfs_port(&event_files),
                           .file_name = {.ptr = "events", .len = 6}, .lock = {.ops = &lock_ops},
                           .lock_key = {.ptr = "lock", .len = 4}, .guard = &guard,
                           .wall = {.ops = &wall_ops},
                           .random = simrng_port(&rng),
                           .outlet = {.deliver = outlet_deliver},
                           .tables = {table_kinds, TABLE_KINDS, table_refs, TABLE_REFS, table_instances, TABLE_INSTANCES},
                           .memory = {.bytes = memory, .size = sizeof memory},
                           .scratch = scratch, .scratch_bytes = sizeof scratch,
                           .group_bytes = PORTER_STEP_BYTES,
                           .window_bytes = RAWFILE_MIN_WINDOW_BYTES,
                           .block_bytes = BLOCK_BYTES,
                           .group_steps = GROUP_STEPS,
                           .refusal_limit = REFUSAL_LIMIT,
                           .reserve_bytes = RESERVE_BYTES,
                           .check_states = true};
}

static mserve_text text_of(const char *text) {
    return (mserve_text){.bytes = mediakit_bytes(text), .len = strlen(text)};
}

static uint32_t fate_of(const void *context, const unsigned char *hash) {
    (void)context;
    if (memcmp(porter_used.hash, hash, UPLOAD_HASH_BYTES) == 0) return MSERVE_FATE_USED;
    return memcmp(porter_erased.hash, hash, UPLOAD_HASH_BYTES) == 0 ? MSERVE_FATE_ERASED : MSERVE_FATE_UNKNOWN;
}

static const mserve_keys_ops porter_keys_ops = {.keys = keys_of};

mserve_config porter_config(void) {
    mserve_config config = {.host = &porter_host, .listener = &listener, .mono = simclock_port(&ticks), .wall = {.ops = &wall_ops},
                            .keys_ops = &porter_keys_ops, .media = &mediakit_store, .exports = &exports};
    config.site = *mediakit_site();
    config.kinds = (mserve_kinds){.system = 0, .asked_kind = KIND_ASKED, .sent_kind = KIND_SENT, .answer_kind = KIND_ANSWER,
                                  .serve_kind = KIND_SERVE, .revoked_kind = KIND_REVOKED,
                                  .finished_kind = KIND_FINISHED, .sweep_kind = KIND_SWEEP};
    config.fate.look = fate_of;
    config.uploads = porter_uploads;
    config.page = text_of("<!doctype html><title>Media</title>");
    config.script = text_of("'use strict';");
    return config;
}

static bool keep_part(media_store *store, porter_item *item, uint32_t part) {
    uint32_t start = part * UPLOAD_PART_BYTES;
    uint32_t len = item->bytes - start < UPLOAD_PART_BYTES ? item->bytes - start : UPLOAD_PART_BYTES;
    mediakit_fill(mediakit_body, len, item->number * SEEDS + part);
    if (media_admit(store, 1, len) != MEDIA_OK) return false;
    if (media_part_write(store, (media_part_id){.upload = 1, .part = 0}, mediakit_body, len) != MEDIA_OK) return false;
    if (media_done(store, 1, 1, &mediakit_stored) != MEDIA_OK) return false;
    memcpy(item->hashes[part].hash, mediakit_stored.parts[0], UPLOAD_HASH_BYTES);
    return true;
}

static bool keep_items(void) {
    static const porter_item all[PORTER_ITEMS] = {
        {.number = PORTER_PHOTO, .bytes = PORTER_PHOTO_BYTES, .type = UPLOAD_TYPE_JPEG, .store = UPLOAD_STORE_MEDIA, .parts = 1},
        {.number = PORTER_VIDEO, .bytes = PORTER_VIDEO_BYTES, .type = UPLOAD_TYPE_MP4, .store = UPLOAD_STORE_MEDIA, .parts = 3},
        {.number = PORTER_EXPORT, .bytes = PORTER_EXPORT_BYTES, .type = UPLOAD_TYPE_MARKDOWN, .store = UPLOAD_STORE_EXPORTS, .parts = 1},
        {.number = PORTER_LOST, .bytes = PORTER_PHOTO_BYTES, .type = UPLOAD_TYPE_PNG, .store = UPLOAD_STORE_MEDIA, .parts = 1}};
    memcpy(porter_items, all, sizeof all);
    for (uint32_t index = 0; index < PORTER_ITEMS; index++) {
        porter_item *item = &porter_items[index];
        media_store *store = item->store == UPLOAD_STORE_EXPORTS ? &exports : &mediakit_store;
        if (item->number == PORTER_LOST) continue;
        for (uint32_t part = 0; part < item->parts; part++) {
            if (!keep_part(store, item, part)) return false;
        }
    }
    return true;
}

static bool stores_start(void) {
    media_store_config storing;
    if (!mediakit_start(MEDIA_PART_BYTES_MAX, 0)) return false;
    if (!simfs_init(&export_files, (simfs_storage){export_storage, sizeof export_storage}, EXPORT_FILES, EXPORT_DATA_BYTES)) return false;
    storing = (media_store_config){.files = simfs_port(&export_files), .cap_bytes = EXPORT_DATA_BYTES, .part_bytes = MEDIA_PART_BYTES_MAX};
    return media_store_init(&exports, &storing) && keep_items();
}

static bool process_start(void) {
    mserve_config config = porter_config();
    static evhost_config hosting;
    uint16_t port = 0;
    hosting = host_config();
    memset(memory, 0, sizeof memory);
    memset(&porter_host, 0, sizeof porter_host);
    memset(&porter_book, 0, sizeof porter_book);
    guard.poisoned = false;
    lock_taken = false;
    if (!plis_init(&listener, porter_net(), NULL) || !mserve_init(&porter_driver, &config)) return false;
    return mserve_listen(&porter_driver, &port) && port != 0 && evhost_open(&porter_host, &hosting, NULL) == EVHOST_OK;
}

bool porter_start(void) {
    if (!simfs_init(&event_files, (simfs_storage){event_storage, sizeof event_storage}, EVENT_FILES, EVENT_DATA_BYTES)) return false;
    simclock_init(&ticks, CLOCK_START_MS);
    simclock_wall_set(&ticks, MEDIAKIT_NOW, 0);
    simrng_seed(&rng, RANDOM_SEED);
    porter_wall_known = true;
    porter_uploads = true;
    porter_mind = PORTER_AGREES;
    memset(&porter_used, 0, sizeof porter_used);
    memset(&porter_erased, 0, sizeof porter_erased);
    porter_net_reset();
    return stores_start() && process_start();
}

bool porter_restart(void) {
    testfit_sure(simfs_revive(&event_files));
    return process_start();
}

void porter_turn_as(const drv_turn *turn) {
    drv port = mserve_driver(&porter_driver);
    port.ops->turn(port.self, turn);
}

void porter_turn(void) {
    drv_turn turn = {.starts = evhost_starts(&porter_host), .accept = true};
    porter_turn_as(&turn);
}

bool porter_run(void) {
    for (uint32_t round = 0; round < ROUNDS; round++) {
        evhost_rc ran = evhost_run(&porter_host, NULL);
        if (ran == EVHOST_IDLE) return true;
        if (ran != EVHOST_OK) return false;
    }
    return false;
}

bool porter_settle(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        porter_turn();
        if (!porter_run()) return false;
    }
    return true;
}

void porter_wait(uint64_t millis) {
    simclock_advance(&ticks, millis);
}

bool porter_rule_push(uint64_t conn) {
    porter_rule rule = {.starts = evhost_starts(&porter_host), .conn = conn};
    evhost_input input = {.system = 0, .kind = KIND_RULE, .len = sizeof rule, .payload = &rule};
    return evhost_push(&porter_host, &input) == EVHOST_OK;
}

bool porter_sweep_push(uint64_t starts) {
    upload_sweep sweep = {.starts = starts};
    evhost_input input = {.system = 0, .kind = KIND_SWEEP, .len = sizeof sweep, .payload = &sweep};
    return evhost_push(&porter_host, &input) == EVHOST_OK;
}

uint32_t porter_queued(void) {
    return evinbox_count(&porter_host.inboxes[0]);
}

bool porter_log_dies(uint64_t step) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = step};
    return simfs_fault(&event_files, &fault);
}
