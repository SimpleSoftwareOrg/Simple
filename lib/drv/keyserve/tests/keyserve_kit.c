#include "lib/drv/keyserve/tests/keyserve_kit.h"

#include <string.h>

#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    LOG_FILES = 8,
    LOG_DATA = 2 * 1024 * 1024,
    LOG_STORAGE = LOG_DATA + 64 * 1024,
    KEY_FILES = 2,
    KEY_DATA = 3 * KEYBOOK_FILE_BYTES,
    KEY_STORAGE = KEY_DATA + KEY_FILES * 1024,
    MEMORY_BYTES = 1024 * 1024,
    TABLE_ROWS = 16,
    SCRATCH_BYTES = 64,
    STEP_BYTES = EV_MAX_EVENT_BYTES + 4096,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 16,
    BLOCK_BYTES = 512,
    ROUNDS = 64,
    SEED = 11,
    CLOCK_START_MS = 5000,
    KEY_FILE_MODE = 0600
};

keyserve keyserve_kit_driver;
evhost keyserve_kit_host;
secrets keyserve_kit_store;
simfs_t keyserve_kit_key_disk;
simfs_t keyserve_kit_log_disk;
bool keyserve_kit_wall_known;
bool keyserve_kit_ana_is_owner;

static const char BOOK_NAME[] = "keys.book";
static const unsigned char PAGE[] = "<!doctype html><title>Keys</title>";
static const unsigned char SCRIPT[] = "'use strict';";
static const unsigned char STYLE[] = "body{margin:0}";
static const unsigned char SHELL[] = "export const shell = 1;";

static const keybook_rule RULES[KEYSERVE_KIT_RULES] = {
    {KEYSERVE_KIT_TEST_KEY, 1, KEYBOOK_FORM_LONG_KEY, KEYBOOK_ACCOUNT_TEST, "ALPHA_TOKEN_TEST",
     {"api.example.com", NULL, NULL, NULL}, "Alpha", "Token", "From the test console"},
    {KEYSERVE_KIT_LIVE_KEY, 1, KEYBOOK_FORM_LONG_KEY, KEYBOOK_ACCOUNT_LIVE, "ALPHA_TOKEN",
     {"api.example.com", NULL, NULL, NULL}, "Alpha", "Token", "From the console"},
    {KEYSERVE_KIT_HOOK_KEY, 0, KEYBOOK_FORM_SHORT_SECRET, KEYBOOK_ACCOUNT_NONE, "HOOK_SECRET",
     {NULL, NULL, NULL, NULL}, "Hooks", "Secret", "Twelve signs or more"}};

static _Alignas(16) unsigned char log_storage[LOG_STORAGE];
static _Alignas(16) unsigned char key_storage[KEY_STORAGE];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
static evplan_kind table_kinds[TABLE_ROWS];
static evplan_ref table_refs[TABLE_ROWS];
static evplan_instance table_instances[TABLE_ROWS];
static plis_t listener;
static simclock_t ticks;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;

static ports_lock_err_t keyserve_kit_lock(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_taken) return PORTS_LOCK_E_BUSY;
    lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t keyserve_kit_unlock(void *context) {
    (void)context;
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool keyserve_kit_locked(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {.acquire = keyserve_kit_lock, .release = keyserve_kit_unlock, .held = keyserve_kit_locked};

static ports_wall_err_t keyserve_kit_wall(void *context, ports_wall_time_t *out) {
    (void)context;
    if (!keyserve_kit_wall_known) return PORTS_WALL_E_UNSYNCED;
    return simclock_wall_now(&ticks, out);
}

static const ports_wall_ops_t wall_ops = {.now_utc = keyserve_kit_wall};

static bool keyserve_kit_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static const signin_store *keyserve_kit_signin(void *context) {
    (void)context;
    return keyserve_kit_keys();
}

static uint32_t keyserve_kit_owner(const void *context, core_str_t email) {
    (void)context;
    if (core_str_eq(email, core_str_from_cstr("ana@example.com"))) return keyserve_kit_ana_is_owner ? KEYSERVE_KIT_ANA : 0;
    return core_str_eq(email, core_str_from_cstr("boris@example.com")) ? KEYSERVE_KIT_BORIS : 0;
}

static uint32_t keyserve_kit_known(const void *context, uint32_t number) {
    const keyserve_kit_state *state = context;
    return number <= KEYBOOK_KEYS ? state->known[number] : 0;
}

static core_str_t keyserve_kit_page(const void *context) {
    const keyserve_kit_state *state = context;
    return (core_str_t){.ptr = state->page, .len = state->page_len};
}

static void keyserve_kit_host_stores(evhost_config *config) {
    config->files = simfs_port(&keyserve_kit_log_disk);
    config->file_name = core_str_from_cstr("events");
    config->lock = (ports_lock_t){.ops = &lock_ops};
    config->lock_key = core_str_from_cstr("events.lock");
    config->guard = &guard;
    config->wall = simclock_wall_port(&ticks);
    config->random = simrng_port(&rng);
    config->outlet = (evhost_outlet){.deliver = keyserve_kit_deliver};
    config->tables = (evplan_tables){table_kinds, TABLE_ROWS, table_refs, TABLE_ROWS, table_instances, TABLE_ROWS};
}

static void keyserve_kit_host_limits(evhost_config *config) {
    config->memory = (evhost_memory){.bytes = memory, .size = sizeof memory};
    config->scratch = scratch;
    config->scratch_bytes = sizeof scratch;
    config->group_bytes = STEP_BYTES;
    config->window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config->block_bytes = BLOCK_BYTES;
    config->group_steps = GROUP_STEPS;
    config->refusal_limit = REFUSAL_LIMIT;
    config->reserve_bytes = KEYSERVE_KIT_INBOX * STEP_BYTES;
    config->check_states = true;
}

static evhost_config keyserve_kit_host_config(void) {
    evhost_config config = {.application = &keyserve_kit_application};
    keyserve_kit_host_stores(&config);
    keyserve_kit_host_limits(&config);
    return config;
}

static const keyserve_asks_ops keyserve_kit_asks_ops = {
    .owner = keyserve_kit_owner, .known = keyserve_kit_known, .page = keyserve_kit_page};

static const keyserve_events_ops keyserve_kit_events_ops = {
    .changed = keyserve_kit_write_changed, .page = keyserve_kit_write_page, .valid = keyserve_kit_valid};

keyserve_config keyserve_kit_config(void) {
    keyserve_config config = {.host = &keyserve_kit_host, .listener = &listener, .store = &keyserve_kit_store, .rules = RULES,
                              .rule_count = KEYSERVE_KIT_RULES, .mono = simclock_port(&ticks), .wall = {.ops = &wall_ops},
                              .random = simrng_port(&rng)};
    config.signin = (keyserve_signin){.site = keyserve_kit_site(), .context = NULL, .keys = keyserve_kit_signin};
    config.asks = (keyserve_asks){.context = &keyserve_kit_book, .ops = &keyserve_kit_asks_ops};
    config.events = (keyserve_events){.system = 0, .changed_kind = KEYSERVE_KIT_CHANGED, .page_kind = KEYSERVE_KIT_PAGE,
                                      .ops = &keyserve_kit_events_ops};
    config.sink = (keyserve_sink){.context = NULL, .say = keyserve_kit_say};
    config.page = (keyserve_text){.bytes = PAGE, .len = sizeof PAGE - 1u};
    config.script = (keyserve_text){.bytes = SCRIPT, .len = sizeof SCRIPT - 1u};
    config.style = (keyserve_text){.bytes = STYLE, .len = sizeof STYLE - 1u};
    config.screen = (keyserve_screen){.context = NULL, .write = keyserve_kit_screen_write};
    config.shell = (keyserve_text){.bytes = SHELL, .len = sizeof SHELL - 1u};
    return config;
}

static bool keyserve_kit_open_keys(void) {
    static char why_memory[SCRATCH_BYTES * 4];
    core_buf_t why;
    secrets_keys_config config = {simfs_port(&keyserve_kit_key_disk), core_str_from_cstr(BOOK_NAME), simrng_port(&rng), RULES,
                                  KEYSERVE_KIT_RULES};
    secrets_rc opened;
    if (!core_buf_init(&why, why_memory, sizeof why_memory)) return false;
    opened = secrets_keys_open(&keyserve_kit_store, &config, &why);
    return opened == SECRETS_OK || opened == SECRETS_E_FILE;
}

static bool keyserve_kit_open_driver(void) {
    keyserve_config config = keyserve_kit_config();
    uint16_t port = 0;
    return keyserve_init(&keyserve_kit_driver, &config) && keyserve_listen(&keyserve_kit_driver, &port) && port != 0;
}

static bool keyserve_kit_open_host(void) {
    evhost_config hosting = keyserve_kit_host_config();
    return evhost_open(&keyserve_kit_host, &hosting, NULL) == EVHOST_OK;
}

bool keyserve_kit_reboot(void) {
    testfit_sure(simfs_revive(&keyserve_kit_key_disk));
    testfit_sure(simfs_revive(&keyserve_kit_log_disk));
    memset(memory, 0, sizeof memory);
    memset(&keyserve_kit_host, 0, sizeof keyserve_kit_host);
    memset(&keyserve_kit_book, 0, sizeof keyserve_kit_book);
    memset(&keyserve_kit_store, 0, sizeof keyserve_kit_store);
    guard.poisoned = false;
    lock_taken = false;
    keyserve_kit_net_reset();
    if (!keyserve_kit_open_keys() || !plis_init(&listener, keyserve_kit_net(), NULL)) return false;
    return keyserve_kit_open_driver() && keyserve_kit_open_host();
}

bool keyserve_kit_lose_log(void) {
    return simfs_init(&keyserve_kit_log_disk, (simfs_storage){log_storage, sizeof log_storage}, LOG_FILES, LOG_DATA);
}

bool keyserve_kit_boot(void) {
    if (!keyserve_kit_lose_log()) return false;
    if (!simfs_init(&keyserve_kit_key_disk, (simfs_storage){key_storage, sizeof key_storage}, KEY_FILES, KEY_DATA)) return false;
    simclock_init(&ticks, CLOCK_START_MS);
    simclock_wall_set(&ticks, KEYSERVE_KIT_NOW, 0);
    simrng_seed(&rng, SEED);
    keyserve_kit_keys()->age_s = 0;
    keyserve_kit_wall_known = true;
    keyserve_kit_ana_is_owner = true;
    keyserve_kit_events_fit = true;
    keyserve_kit_event_bent = false;
    keyserve_kit_host_stops = false;
    keyserve_kit_lines_reset();
    keyserve_kit_screen_reset();
    return keyserve_kit_reboot();
}

bool keyserve_kit_start(void) {
    return keyserve_kit_boot() && keyserve_kit_settle(KEYSERVE_KIT_RULES + 2) && keyserve_kit_driver.opening.settled;
}

bool keyserve_kit_restart(void) {
    return keyserve_kit_reboot() && keyserve_kit_settle(KEYSERVE_KIT_RULES * 2 + 2) && keyserve_kit_driver.opening.settled;
}

void keyserve_kit_turn_as(bool low_space, uint32_t away_ms) {
    drv port = keyserve_driver(&keyserve_kit_driver);
    drv_turn turn = {.starts = evhost_starts(&keyserve_kit_host), .accept = true, .low_space = low_space, .away_ms = away_ms};
    port.ops->turn(port.self, &turn);
}

void keyserve_kit_turn(void) {
    keyserve_kit_turn_as(false, 0);
}

bool keyserve_kit_run(void) {
    for (uint32_t round = 0; round < ROUNDS; round++) {
        evhost_rc ran = evhost_run(&keyserve_kit_host, NULL);
        if (ran == EVHOST_IDLE) return true;
        if (ran != EVHOST_OK) return false;
    }
    return false;
}

bool keyserve_kit_settle(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        keyserve_kit_turn();
        if (!keyserve_kit_run()) return false;
    }
    return true;
}

void keyserve_kit_wait(uint64_t millis) {
    simclock_advance(&ticks, millis);
}

bool keyserve_kit_push_page(void) {
    unsigned char bytes[KEYSERVE_EVENT_BYTES];
    evhost_input input = {.system = 0, .kind = KEYSERVE_KIT_PAGE, .len = 0, .payload = bytes};
    input.len = keyserve_kit_write_page(core_str_from_cstr(keyserve_kit_address), bytes, sizeof bytes);
    return evhost_push(&keyserve_kit_host, &input) == EVHOST_OK;
}

bool keyserve_kit_key_fault(simfs_fault_kind_t kind, uint64_t step) {
    simfs_fault_t fault = {.kind = kind, .arg = step};
    return simfs_fault(&keyserve_kit_key_disk, &fault);
}

bool keyserve_kit_log_fault(simfs_fault_kind_t kind, uint64_t step) {
    simfs_fault_t fault = {.kind = kind, .arg = step};
    return simfs_fault(&keyserve_kit_log_disk, &fault);
}

bool keyserve_kit_lose_book(void) {
    return simfs_remove(&keyserve_kit_key_disk, core_str_from_cstr(BOOK_NAME)) == PORTS_KFS_OK;
}

bool keyserve_kit_damage_book(void) {
    ports_kfs_t dir = simfs_port(&keyserve_kit_key_disk);
    return dir.ops->replace(dir.ctx, core_str_from_cstr(BOOK_NAME), (ports_bytes_t){PAGE, sizeof PAGE}, KEY_FILE_MODE) == PORTS_KFS_OK;
}

size_t keyserve_kit_disk_runs(core_str_t value) {
    return keyserve_kit_runs(memory, sizeof memory, value) + keyserve_kit_runs(log_storage, sizeof log_storage, value);
}
