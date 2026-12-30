#include "lib/drv/keystore/tests/kit.h"

#include <string.h>

#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    EVENT_DATA_BYTES = 4 * 1024 * 1024,
    EVENT_STORAGE_BYTES = EVENT_DATA_BYTES + 64 * 1024,
    MEMORY_BYTES = 1024 * 1024,
    STEP_BYTES = 4 * EV_MAX_EVENT_BYTES,
    INBOX_BYTES = 4 * EV_MAX_EVENT_BYTES,
    INBOX_INPUTS = 4,
    CLOCK_START_MS = 1000,
    WALL_SECONDS = 1800000000,
    RUN_MOST = 8,
    TABLES = 8,
    KIND_SEEN = EV_SCOPE_KINDS
};

keystore kit_keystore;
made_store kit_made;
simclock_t kit_clock;
kit_seen kit_folded;
evhost kit_host;

const char kit_value_one[] = "123456:made-up-value-one-made-up-value-one";
const char kit_value_two[] = "654321:made-up-value-two-made-up-value-two";

const keybook_rule kit_rules[MADE_ENTRIES] = {
    {.number = 1, .name = "MADE_UP_BOT", .host_count = 1, .hosts = {"one.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .service = "One", .title = "Key", .hint = ""},
    {.number = 5, .name = "MADE_UP_BOT_TEST", .host_count = 2, .hosts = {"one.example", "two.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .service = "Two", .title = "Key", .hint = ""},
    {.number = 32, .name = "MADE_UP_LONG", .host_count = 1, .hosts = {"two.example"}, .form = KEYBOOK_FORM_LONG_KEY,
     .service = "Two", .title = "Key", .hint = ""}};

static const ev_field picture_fields[] = {
    {.name = "at_utc", .scalar = EV_I64, .offset = offsetof(kit_picture, at_utc), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(kit_picture, state), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(kit_picture, reserved), .count = 7},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(kit_picture, held), .count = KEYSTORE_KEYS, .bounded = true, .low = 0, .high = 4},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(kit_picture, version), .count = KEYSTORE_KEYS}};

static const ev_entry picture_entry = {.name = "made.store_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(kit_picture),
                                       .fields = picture_fields, .field_count = 5};
static const ev_entry *const entries[] = {&picture_entry};
static const ev_catalog catalog = {.name = "desk.made", .scope = 1, .entries = entries, .entry_count = 1};

static void fold_picture(void *state, const ev_head *head, const unsigned char *payload) {
    kit_seen *seen = state;
    (void)head;
    if (seen->count < KIT_PICTURES) memcpy(&seen->pictures[seen->count], payload, sizeof(kit_picture));
    seen->count++;
}

static const ev_fold folds[] = {{.kind = KIND_SEEN, .least = sizeof(kit_picture), .entry = &picture_entry, .fold = fold_picture}};
static const ev_selector selectors[] = {{.name = "made.seen", .offset = 0, .bytes = sizeof(kit_seen), .folds = folds, .fold_count = 1}};
static const ev_module module = {.name = "made.keeper", .selectors = selectors, .selector_count = 1, .state_bytes = sizeof(kit_seen)};
static const ev_instance instances[] = {{.module = &module, .state = &kit_folded, .state_bytes = sizeof(kit_seen)}};
static const ev_subsystem subsystems[] = {{.name = "made", .catalog = &catalog, .instances = instances, .instance_count = 1}};
static const ev_kind_ref inputs[] = {{.kind = KIND_SEEN, .entry = &picture_entry}};
static const ev_system desk = {.name = "desk", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs, .input_count = 1,
                               .step_bytes = STEP_BYTES, .inbox_bytes = INBOX_BYTES, .inbox_inputs = INBOX_INPUTS};
static const ev_system *const systems[] = {&desk};
static const ev_application application = {.name = "keystore", .systems = systems, .system_count = 1};

static evplan_kind kinds[TABLES];
static evplan_ref refs[TABLES];
static evplan_instance planned[TABLES];
static _Alignas(16) unsigned char event_storage[EVENT_STORAGE_BYTES];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[64];
static simfs_t files;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static char fetched_bytes[KEYSTORE_VALUE_MAX + 1];
static core_buf_t fetched;

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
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

static bool deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static void host_room(evhost_config *config) {
    config->guard = &guard;
    config->tables = (evplan_tables){kinds, TABLES, refs, TABLES, planned, TABLES};
    config->memory = (evhost_memory){.bytes = memory, .size = sizeof memory};
    config->scratch = scratch;
    config->scratch_bytes = sizeof scratch;
    config->group_bytes = STEP_BYTES;
    config->window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config->block_bytes = 512;
    config->group_steps = 8;
    config->refusal_limit = 8;
    config->reserve_bytes = (uint64_t)INBOX_INPUTS * STEP_BYTES;
}

static bool host_open(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &application;
    config.files = simfs_port(&files);
    config.file_name = core_str_from_cstr("events");
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config.lock_key = core_str_from_cstr("events.lock");
    config.wall = simclock_wall_port(&kit_clock);
    config.random = simrng_port(&rng);
    config.outlet = (evhost_outlet){.context = NULL, .deliver = deliver};
    host_room(&config);
    config.check_states = true;
    return evhost_open(&kit_host, &config, NULL) == EVHOST_OK;
}

static uint32_t write_picture(const keystore_news *news, unsigned char *bytes, uint32_t capacity) {
    kit_picture picture;
    memset(&picture, 0, sizeof picture);
    if (capacity < sizeof picture) return 0;
    picture.at_utc = news->at_utc;
    picture.state = news->state & UINT8_MAX;
    for (size_t index = 0; index < KEYSTORE_KEYS; index++) {
        picture.held[index] = news->keys[index].held & UINT8_MAX;
        picture.version[index] = news->keys[index].version;
    }
    memcpy(bytes, &picture, sizeof picture);
    return sizeof picture;
}

keystore_config keystore_kit_config(void) {
    keystore_config config;
    memset(&config, 0, sizeof config);
    config.host = &kit_host;
    config.sys = &made_sys;
    config.sys_context = &kit_made;
    config.mono = simclock_port(&kit_clock);
    config.wall = simclock_wall_port(&kit_clock);
    config.socket = core_str_from_cstr("/made/up/store.sock");
    config.folder = core_str_from_cstr("posting");
    config.role = core_str_from_cstr(made_role);
    config.secret = core_str_from_cstr(made_secret);
    config.rules = kit_rules;
    config.rule_count = MADE_ENTRIES;
    config.events = (keystore_events){.system = 0, .kind = KIND_SEEN, .write = write_picture};
    return config;
}

bool keystore_kit_start(void) {
    keystore_config config = keystore_kit_config();
    memset(&kit_host, 0, sizeof kit_host);
    memset(&kit_folded, 0, sizeof kit_folded);
    simclock_init(&kit_clock, CLOCK_START_MS);
    simclock_wall_set(&kit_clock, WALL_SECONDS, 0);
    simrng_seed(&rng, 17);
    guard.poisoned = false;
    lock_taken = false;
    testfit_sure(simfs_init(&files, (simfs_storage){event_storage, sizeof event_storage}, 4, EVENT_DATA_BYTES));
    made_store_init(&kit_made, &kit_clock);
    kit_made.entries[KIT_KEY_ONE] = (made_entry){.path = "made-up-bot", .value = kit_value_one, .version = 1, .there = true};
    kit_made.entries[KIT_KEY_TWO] = (made_entry){.path = "made-up-bot-test", .value = kit_value_two, .version = 3, .there = true};
    kit_made.entries[KIT_KEY_THREE] = (made_entry){.path = "made-up-long", .value = "", .version = 1, .there = true};
    return host_open() && keystore_init(&kit_keystore, &config);
}

keystore_rc kit_fetch(const char *name, const char *host) {
    keystore_ask ask = {.name = core_str_from_cstr(name), .host = core_str_from_cstr(host)};
    kit_forget_fetched();
    return keystore_fetch(&kit_keystore, &ask, &fetched);
}

core_str_t kit_fetched(void) { return core_buf_str(&fetched); }

void kit_forget_fetched(void) {
    memset(fetched_bytes, 0, sizeof fetched_bytes);
    CORE_BUF_START(&fetched, fetched_bytes);
}

void keystore_kit_turn(void) {
    drv port = keystore_driver(&kit_keystore);
    drv_turn turn = {.wait_ms = 0, .starts = evhost_starts(&kit_host), .accept = true};
    port.turn(port.self, &turn);
    for (uint32_t round = 0; round < RUN_MOST && evhost_run(&kit_host, NULL) == EVHOST_OK; round++) {}
}

void kit_run_ms(uint64_t wait_ms) {
    drv port = keystore_driver(&kit_keystore);
    uint64_t end = keystore_kit_config().mono.ops->now_ms(&kit_clock) + wait_ms;
    for (;;) {
        uint64_t now;
        uint32_t idle;
        keystore_kit_turn();
        now = keystore_kit_config().mono.ops->now_ms(&kit_clock);
        idle = port.idle_ms(port.self);
        if (now >= end) break;
        simclock_advance(&kit_clock, idle > end - now ? end - now : idle);
    }
}

const kit_picture *keystore_kit_last(void) {
    static const kit_picture nothing;
    if (kit_folded.count == 0 || kit_folded.count > KIT_PICTURES) return &nothing;
    return &kit_folded.pictures[kit_folded.count - 1u];
}

static bool area_holds(const void *area, size_t bytes, const char *text) {
    const char *bytes_at = area;
    size_t len = strlen(text);
    for (size_t start = 0; start + len <= bytes; start++) {
        if (bytes_at[start] == text[0] && memcmp(bytes_at + start, text, len) == 0) return true;
    }
    return false;
}

bool keystore_kit_driver_holds(const char *text) { return area_holds(&kit_keystore, sizeof kit_keystore, text); }

bool kit_logged(const char *text) { return area_holds(event_storage, sizeof event_storage, text); }
