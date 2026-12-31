#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/hookserve/tests/fixture.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    EVENT_FILES = 8,
    EVENT_DATA_BYTES = 4 * 1024 * 1024,
    EVENT_STORAGE_BYTES = EVENT_DATA_BYTES + 64 * 1024,
    BLOB_FILES = 128,
    BLOB_DATA_BYTES = 4 * 1024 * 1024,
    BLOB_STORAGE_BYTES = BLOB_DATA_BYTES + 16 * 1024,
    SECRET_FILES = 4,
    SECRET_DATA_BYTES = 4096,
    SECRET_STORAGE_BYTES = SECRET_DATA_BYTES + 1024,
    MEMORY_BYTES = 1024 * 1024,
    TABLE_KINDS = 16,
    TABLE_REFS = 16,
    TABLE_INSTANCES = 4,
    SCRATCH_BYTES = 64,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 16,
    BLOCK_BYTES = 512,
    RANDOM_SEED = 11,
    CLOCK_START_MS = 5000,
    STEP_BYTES = EV_MAX_EVENT_BYTES + 4096,
    INBOX_INPUTS = 4
};

hookserve fixture_driver;
blobs fixture_blobs;
evhost fixture_host;
secrets fixture_secrets;
simclock_t fixture_clock;
simfs_t fixture_event_fs;
simfs_t fixture_blob_fs;

const uint8_t fixture_page_secret[] = "fixture-page-secret-0001";
const size_t fixture_page_secret_bytes = sizeof fixture_page_secret - 1u;
const uint8_t fixture_instagram_secret[] = "fixture-instagram-secret-0001";
const size_t fixture_instagram_secret_bytes = sizeof fixture_instagram_secret - 1u;
const uint8_t fixture_page_token[] = "fixture-page-token-0001";
const size_t fixture_page_token_bytes = sizeof fixture_page_token - 1u;
const uint8_t fixture_instagram_token[] = "fixture-instagram-token-0001";
const size_t fixture_instagram_token_bytes = sizeof fixture_instagram_token - 1u;

static const char FIXTURE_CREDENTIALS[] =
    "PAGE_SECRET=fixture-page-secret-0001\n"
    "PAGE_TOKEN=fixture-page-token-0001\n"
    "INSTAGRAM_SECRET=fixture-instagram-secret-0001\n"
    "INSTAGRAM_TOKEN=fixture-instagram-token-0001\n";
static const uint8_t FIXTURE_PAGE_PATH[] = "/hooks/page";
static const uint8_t FIXTURE_INSTAGRAM_PATH[] = "/hooks/instagram";

static _Alignas(16) unsigned char fixture_event_storage[EVENT_STORAGE_BYTES];
static _Alignas(16) unsigned char fixture_blob_storage[BLOB_STORAGE_BYTES];
static _Alignas(16) unsigned char fixture_secret_storage[SECRET_STORAGE_BYTES];
static _Alignas(8) unsigned char fixture_memory[MEMORY_BYTES];
static _Alignas(8) unsigned char fixture_scratch[SCRATCH_BYTES];
static evplan_kind fixture_table_kinds[TABLE_KINDS];
static evplan_ref fixture_table_refs[TABLE_REFS];
static evplan_instance fixture_table_instances[TABLE_INSTANCES];
static blobs_windows fixture_windows;
static plis_t fixture_listener;
static simfs_t fixture_secret_fs;
static simrng_t fixture_random;
static rawfile_guard fixture_guard;
static char fixture_why_memory[4096];
static uint64_t fixture_start_value;
static bool fixture_lock_taken;

static ports_lock_err_t fixture_lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (fixture_lock_taken) return PORTS_LOCK_E_BUSY;
    fixture_lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t fixture_lock_release(void *context) {
    (void)context;
    fixture_lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool fixture_lock_held(void *context) {
    (void)context;
    return fixture_lock_taken;
}

static const ports_lock_ops_t fixture_lock_ops = {
    .acquire = fixture_lock_acquire, .release = fixture_lock_release, .held = fixture_lock_held};

static bool fixture_outlet_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static void fixture_host_stores(evhost_config *config) {
    config->files = simfs_port(&fixture_event_fs);
    config->file_name = core_str_from_cstr("events");
    config->lock = (ports_lock_t){.ops = &fixture_lock_ops};
    config->lock_key = core_str_from_cstr("events.lock");
    config->guard = &fixture_guard;
    config->wall = simclock_wall_port(&fixture_clock);
    config->random = simrng_port(&fixture_random);
    config->outlet = (evhost_outlet){.deliver = fixture_outlet_deliver};
    config->tables = (evplan_tables){fixture_table_kinds, TABLE_KINDS, fixture_table_refs, TABLE_REFS,
                                      fixture_table_instances, TABLE_INSTANCES};
}

static void fixture_host_limits(evhost_config *config) {
    config->memory = (evhost_memory){.bytes = fixture_memory, .size = sizeof fixture_memory};
    config->scratch = fixture_scratch;
    config->scratch_bytes = sizeof fixture_scratch;
    config->group_bytes = STEP_BYTES;
    config->window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config->block_bytes = BLOCK_BYTES;
    config->group_steps = GROUP_STEPS;
    config->refusal_limit = REFUSAL_LIMIT;
    config->reserve_bytes = INBOX_INPUTS * STEP_BYTES;
    config->check_states = true;
}

static evhost_config fixture_host_config(void) {
    evhost_config config = {0};
    config.application = &fixture_application;
    fixture_host_stores(&config);
    fixture_host_limits(&config);
    return config;
}

hookserve_config hookserve_test_config(void) {
    hookserve_config config = {.host = &fixture_host,
                               .listener = &fixture_listener,
                               .mono = simclock_port(&fixture_clock),
                               .wall = simclock_wall_port(&fixture_clock),
                               .secret_store = &fixture_secrets,
                               .blob_store = &fixture_blobs,
                               .hooks = {{FIXTURE_PAGE_PATH, sizeof FIXTURE_PAGE_PATH - 1u},
                                         {FIXTURE_INSTAGRAM_PATH, sizeof FIXTURE_INSTAGRAM_PATH - 1u}},
                               .page_secret_name = core_str_from_cstr("PAGE_SECRET"),
                               .page_token_name = core_str_from_cstr("PAGE_TOKEN"),
                               .instagram_secret_name = core_str_from_cstr("INSTAGRAM_SECRET"),
                               .instagram_token_name = core_str_from_cstr("INSTAGRAM_TOKEN"),
                               .system = FIXTURE_SYSTEM,
                               .received_kind = FIXTURE_KIND_HOOK,
                               .blob_kind = FIXTURE_KIND_STORED};
    return config;
}

static bool fixture_load_secrets(void) {
    core_buf_t why;
    ports_kfs_t files = simfs_port(&fixture_secret_fs);
    if (!core_buf_init(&why, fixture_why_memory, sizeof fixture_why_memory)) return false;
    return secrets_load(&fixture_secrets, files, core_str_from_cstr("credentials"), &why) == SECRETS_OK;
}

static bool fixture_write_credentials(void) {
    ports_kfs_t files = simfs_port(&fixture_secret_fs);
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
            (ports_bytes_t){FIXTURE_CREDENTIALS, sizeof FIXTURE_CREDENTIALS - 1u}, 0600) == PORTS_KFS_OK;
}

static bool fixture_start_blobs(void) {
    blobs_kinds row = {.system = FIXTURE_SYSTEM, .stored_kind = FIXTURE_KIND_STORED, .stored_only = true};
    blobs_config config = {.host = &fixture_host,
                           .files = simfs_port(&fixture_blob_fs),
                           .kinds = &row,
                           .windows = &fixture_windows,
                           .keep_free_bytes = 0,
                           .kind_count = 1};
    return blobs_init(&fixture_blobs, &config);
}

static bool fixture_start_hookserve(void) {
    hookserve_config config = hookserve_test_config();
    uint16_t port = 0;
    if (!hookserve_init(&fixture_driver, &config)) return false;
    return hookserve_listen(&fixture_driver, &port) && port != 0;
}

static bool fixture_start_host(void) {
    evhost_config hosting = fixture_host_config();
    evhost_set_blobs(&fixture_host, blobs_window, &fixture_blobs);
    if (evhost_open(&fixture_host, &hosting, NULL) != EVHOST_OK) return false;
    fixture_start_value = evhost_starts(&fixture_host);
    return true;
}

static bool fixture_process_start(void) {
    memset(fixture_memory, 0, sizeof fixture_memory);
    memset(&fixture_host, 0, sizeof fixture_host);
    memset(&fixture_book, 0, sizeof fixture_book);
    fixture_guard.poisoned = false;
    fixture_lock_taken = false;
    hookserve_test_net_reset();
    if (!fixture_load_secrets()) return false;
    if (!plis_init(&fixture_listener, hookserve_test_net(), NULL)) return false;
    if (!fixture_start_blobs()) return false;
    if (!fixture_start_hookserve()) return false;
    if (!fixture_start_host()) return false;
    return true;
}

bool hookserve_test_start(void) {
    memset(&fixture_book, 0, sizeof fixture_book);
    if (!simfs_init(&fixture_event_fs, (simfs_storage){fixture_event_storage, sizeof fixture_event_storage}, EVENT_FILES, EVENT_DATA_BYTES)) return false;
    if (!simfs_init(&fixture_blob_fs, (simfs_storage){fixture_blob_storage, sizeof fixture_blob_storage}, BLOB_FILES, BLOB_DATA_BYTES)) return false;
    if (!simfs_init(&fixture_secret_fs, (simfs_storage){fixture_secret_storage, sizeof fixture_secret_storage}, SECRET_FILES, SECRET_DATA_BYTES)) return false;
    simclock_init(&fixture_clock, CLOCK_START_MS);
    simclock_wall_set(&fixture_clock, FIXTURE_WALL_SECONDS, 0);
    simrng_seed(&fixture_random, RANDOM_SEED);
    if (!fixture_write_credentials()) return false;
    return fixture_process_start();
}

bool hookserve_test_restart(void) {
    testfit_sure(simfs_revive(&fixture_event_fs));
    testfit_sure(simfs_revive(&fixture_blob_fs));
    return fixture_process_start();
}

void hookserve_test_turn(void) {
    drv_turn turn = {.starts = fixture_start_value, .accept = true};
    drv port = hookserve_driver(&fixture_driver);
    port.ops->turn(port.self, &turn);
}

bool hookserve_test_run(void) {
    for (uint32_t round = 0; round < 64; round++) {
        evhost_rc ran = evhost_run(&fixture_host, NULL);
        if (ran == EVHOST_IDLE) return true;
        if (ran != EVHOST_OK) return false;
    }
    return false;
}

bool hookserve_test_settle(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        hookserve_test_turn();
        if (evhost_is_open(&fixture_host) && !hookserve_test_run()) return false;
    }
    return true;
}

void hookserve_test_wait(uint64_t millis) {
    simclock_advance(&fixture_clock, millis);
}

void hookserve_test_blobs_low_space(bool low_space) {
    drv port = blobs_driver(&fixture_blobs);
    drv_turn turn = {.starts = fixture_start_value, .low_space = low_space};
    port.ops->turn(port.self, &turn);
}

static ports_kfs_dirent_t fixture_listing[32];
static char fixture_after_text[PORTS_KFS_NAME_MAX + 1];

uint32_t hookserve_test_blob_files(void) {
    ports_kfs_t files = simfs_port(&fixture_blob_fs);
    size_t after_len = 0;
    uint32_t total = 0;
    fixture_after_text[0] = '\0';
    for (;;) {
        uint32_t count = 0;
        bool more = false;
        core_str_t after = {fixture_after_text, after_len};
        if (files.ops->list(files.ctx, after, (ports_kfs_page_t){fixture_listing, 32, &count, &more}) != PORTS_KFS_OK) return 0;
        total += count;
        if (!more || count == 0) return total;
        after_len = fixture_listing[count - 1u].name_len;
        memcpy(fixture_after_text, fixture_listing[count - 1u].name, after_len);
    }
}

bool hookserve_test_blob_is(const unsigned char *hash, const uint8_t *bytes, uint32_t length) {
    uint32_t got = 0;
    const unsigned char *window = blobs_window(&fixture_blobs, hash, &got);
    if (window == NULL || got != length) return false;
    return length == 0 || memcmp(window, bytes, length) == 0;
}

bool hookserve_test_blob_hides(const unsigned char *hash, const uint8_t *needle, size_t needle_length) {
    uint32_t got = 0;
    const unsigned char *window = blobs_window(&fixture_blobs, hash, &got);
    if (window == NULL) return false;
    return hookserve_test_body_hides(window, got, needle, needle_length);
}

bool hookserve_test_hash(const uint8_t *bytes, size_t length, unsigned char *hash) {
    return sha256_of(bytes, length, hash);
}

bool hookserve_test_hook_hides(const hooks_received *record, const uint8_t *needle, size_t needle_length) {
    uint8_t raw[HOOKS_RECEIVED_BYTES];
    memcpy(raw, record, sizeof raw);
    return hookserve_test_body_hides(raw, sizeof raw, needle, needle_length);
}

uint64_t hookserve_test_blob_steps(void) {
    return simfs_steps(&fixture_blob_fs);
}

bool hookserve_test_body_hides(const uint8_t *bytes, size_t length, const uint8_t *needle, size_t needle_length) {
    if (needle_length == 0 || needle_length > length) return true;
    for (size_t start = 0; start + needle_length <= length; start++) {
        if (memcmp(bytes + start, needle, needle_length) == 0) return false;
    }
    return true;
}
