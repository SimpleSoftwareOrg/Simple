#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"

enum {
    KIT_FILES = 4,
    KIT_DATA = 4 * 1024 * 1024,
    KIT_STORAGE = KIT_DATA + 64 * 1024,
    KIT_MEMORY = 1024 * 1024,
    KIT_ROWS = 16,
    KIT_SCRATCH = 64,
    KIT_BLOCK = 512,
    KIT_STEP = EV_MAX_EVENT_BYTES + 4096,
    KIT_INBOX = 4,
    KIT_SEED = 11,
    KIT_REFUSALS = 16,
    KIT_GROUP_STEPS = 8,
    KIT_CLOCK_START_MS = 5000,
    KIT_KIND = EV_SCOPE_KINDS
};

typedef struct pageserve_kit_note {
    uint64_t value;
} pageserve_kit_note;

pageserve pageserve_kit_driver;
evhost pageserve_kit_host;
signin_store pageserve_kit_keys;
bool pageserve_kit_wall_known;

const char pageserve_kit_origin[] = "https://pages.example.org";

static const unsigned char SHELL[] = "<!doctype html><title>Club</title><link rel=stylesheet href=/app/000000000000/club.css>"
                                     "<script type=module src=/app/000000000000/club.js></script>";
static pageserve_text shell = {.bytes = SHELL, .len = sizeof SHELL - 1u};
static const unsigned char SCRIPT[] = "export const club = 1;";
static const unsigned char STYLE[] = "body{margin:0}";
static const pageserve_file FILES[] = {
    {.name = "club.js", .type = "text/javascript; charset=utf-8", .bytes = SCRIPT, .len = sizeof SCRIPT - 1u},
    {.name = "club.css", .type = "text/css; charset=utf-8", .bytes = STYLE, .len = sizeof STYLE - 1u}};

static _Alignas(16) unsigned char disk_storage[KIT_STORAGE];
static _Alignas(8) unsigned char memory[KIT_MEMORY];
static _Alignas(8) unsigned char scratch[KIT_SCRATCH];
static evplan_kind table_kinds[KIT_ROWS];
static evplan_ref table_refs[KIT_ROWS];
static evplan_instance table_instances[KIT_ROWS];
static simfs_t disk;
static plis_t listener;
static simclock_t ticks;
static simrng_t rng;
static rawfile_guard guard;
bool pageserve_kit_low_space;
static bool lock_taken;
static pageserve_kit_note noted;

static const ev_field note_fields[] = {{.name = "value", .scalar = EV_U64, .offset = 0, .count = 1}};
static const ev_entry note_entry = {.name = "kit.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(pageserve_kit_note), .fields = note_fields, .field_count = 1};

static void pageserve_kit_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    memcpy(state, payload, sizeof(pageserve_kit_note));
}

static const ev_fold folds[] = {
    {.kind = KIT_KIND, .least = sizeof(pageserve_kit_note), .entry = &note_entry, .fold = pageserve_kit_fold}};
static const ev_selector selectors[] = {
    {.name = "kit.noted", .offset = 0, .bytes = sizeof(pageserve_kit_note), .folds = folds, .fold_count = 1}};
static const ev_module module = {.name = "kit.keeper", .selectors = selectors, .selector_count = 1,
                                 .state_bytes = sizeof(pageserve_kit_note)};
static const ev_instance instances[] = {{.module = &module, .state = &noted, .state_bytes = sizeof noted}};
static const ev_entry *const entries[] = {&note_entry};
static const ev_catalog catalog = {.name = "fixture.kit", .scope = 1, .entries = entries, .entry_count = 1};
static const ev_subsystem subsystems[] = {{.name = "kit", .catalog = &catalog, .instances = instances, .instance_count = 1}};
static const ev_kind_ref inputs[] = {{.kind = KIT_KIND, .entry = &note_entry}};
static const ev_system kit_system = {.name = "fixture", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs,
                                     .input_count = 1, .step_bytes = KIT_STEP, .inbox_bytes = KIT_INBOX * KIT_STEP,
                                     .inbox_inputs = KIT_INBOX};
static const ev_system *const systems[] = {&kit_system};
static const ev_application application = {.name = "fixture", .systems = systems, .system_count = 1};

static ports_lock_err_t pageserve_kit_lock(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_taken) return PORTS_LOCK_E_BUSY;
    lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t pageserve_kit_unlock(void *context) {
    (void)context;
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool pageserve_kit_locked(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {
    .acquire = pageserve_kit_lock, .release = pageserve_kit_unlock, .held = pageserve_kit_locked};

static ports_wall_err_t pageserve_kit_wall(void *context, ports_wall_time_t *out) {
    (void)context;
    if (!pageserve_kit_wall_known) return PORTS_WALL_E_UNSYNCED;
    return simclock_wall_now(&ticks, out);
}

static const ports_wall_ops_t wall_ops = {.now_utc = pageserve_kit_wall};

static bool pageserve_kit_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static const signin_store *pageserve_kit_signin(void *context) {
    return context;
}

static evhost_config pageserve_kit_host_config(void) {
    evhost_config config = {.application = &application, .files = simfs_port(&disk), .guard = &guard,
                            .wall = simclock_wall_port(&ticks), .random = simrng_port(&rng), .check_states = true};
    config.file_name = core_str_from_cstr("events");
    config.lock = (ports_lock_t){.ops = &lock_ops};
    config.lock_key = core_str_from_cstr("events.lock");
    config.outlet = (evhost_outlet){.deliver = pageserve_kit_deliver};
    config.tables = (evplan_tables){table_kinds, KIT_ROWS, table_refs, KIT_ROWS, table_instances, KIT_ROWS};
    config.memory = (evhost_memory){.bytes = memory, .size = sizeof memory};
    config.scratch = scratch;
    config.scratch_bytes = sizeof scratch;
    config.group_bytes = KIT_STEP;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = KIT_BLOCK;
    config.group_steps = KIT_GROUP_STEPS;
    config.refusal_limit = KIT_REFUSALS;
    config.reserve_bytes = KIT_INBOX * KIT_STEP;
    return config;
}

static bool pageserve_kit_keys_load(void) {
    static unsigned char room[KEYSET_SCRATCH_BYTES];
    keyset_doc_stats_t stats;
    keyset_scratch_t parsing = {.bytes = room, .cap = sizeof room};
    core_str_t host = hostsim_issuer_host();
    memset(&pageserve_kit_keys, 0, sizeof pageserve_kit_keys);
    if (host.len == 0 || host.len > sizeof pageserve_kit_keys.issuer) return false;
    memcpy(pageserve_kit_keys.issuer, host.ptr, host.len);
    memcpy(&pageserve_kit_keys.issuer_bytes, &host.len, sizeof pageserve_kit_keys.issuer_bytes);
    pageserve_kit_keys.age_known = 1;
    return keyset_parse_doc(hostsim_jwks(), parsing, &pageserve_kit_keys.store, &stats) == KEYSET_OK;
}

pageserve_config pageserve_kit_config(void) {
    pageserve_config config = {.host = &pageserve_kit_host, .listener = &listener, .mono = simclock_port(&ticks),
                               .wall = {.ops = &wall_ops}, .files = FILES, .file_count = sizeof FILES / sizeof FILES[0],
                               .files_mark = "000000000000", .base_offset_s = 7200};
    config.signin.site.origin = core_str_from_cstr(pageserve_kit_origin);
    config.signin.site.token.issuer = hostsim_setting("issuer");
    config.signin.site.token.audience = hostsim_setting("page_audience");
    config.signin.context = &pageserve_kit_keys;
    config.signin.keys = pageserve_kit_signin;
    static const pageserve_sink_ops kit_sink_ops = {.say = pageserve_kit_say};
    config.asks = pageserve_kit_asks();
    config.sink.ops = &kit_sink_ops;
    config.shell = shell;
    return config;
}

static bool pageserve_kit_open(void) {
    static evhost_config hosting;
    static pageserve_config config;
    uint16_t port = 0;
    hosting = pageserve_kit_host_config();
    config = pageserve_kit_config();
    memset(memory, 0, sizeof memory);
    memset(&pageserve_kit_host, 0, sizeof pageserve_kit_host);
    lock_taken = false;
    if (!plis_init(&listener, pageserve_kit_net(), NULL)) return false;
    if (!pageserve_init(&pageserve_kit_driver, &config) || !pageserve_listen(&pageserve_kit_driver, &port)) return false;
    if (port == 0 || evhost_open(&pageserve_kit_host, &hosting, NULL) != EVHOST_OK) return false;
    pageserve_kit_turns(1);
    return true;
}

bool pageserve_kit_start_shell(pageserve_text own) {
    shell = own;
    pageserve_kit_low_space = false;
    if (!simfs_init(&disk, (simfs_storage){disk_storage, sizeof disk_storage}, KIT_FILES, KIT_DATA)) return false;
    simclock_init(&ticks, KIT_CLOCK_START_MS);
    simclock_wall_set(&ticks, PAGESERVE_KIT_NOW, 0);
    simrng_seed(&rng, KIT_SEED);
    guard.poisoned = false;
    pageserve_kit_wall_known = true;
    pageserve_kit_lines_reset();
    pageserve_kit_asks_reset();
    pageserve_kit_net_reset();
    return pageserve_kit_keys_load() && pageserve_kit_open();
}

bool pageserve_kit_start(void) {
    return pageserve_kit_start_shell((pageserve_text){.bytes = SHELL, .len = sizeof SHELL - 1u});
}

bool pageserve_kit_restart(void) {
    static evhost_config hosting;
    hosting = pageserve_kit_host_config();
    evhost_close(&pageserve_kit_host);
    memset(memory, 0, sizeof memory);
    memset(&pageserve_kit_host, 0, sizeof pageserve_kit_host);
    return evhost_open(&pageserve_kit_host, &hosting, NULL) == EVHOST_OK;
}

void pageserve_kit_turn_away(uint32_t away_ms) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    drv_turn turn = {.starts = evhost_starts(&pageserve_kit_host), .accept = false, .low_space = pageserve_kit_low_space, .away_ms = away_ms};
    port.ops->turn(port.self, &turn);
}

void pageserve_kit_turn_outside(uint32_t outside_ms) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    drv_turn turn = {.starts = evhost_starts(&pageserve_kit_host), .low_space = pageserve_kit_low_space, .away_ms = outside_ms, .outside_ms = outside_ms};
    port.ops->turn(port.self, &turn);
}

void pageserve_kit_turns(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) pageserve_kit_turn_away(0);
}

void pageserve_kit_wait(uint64_t millis) {
    simclock_advance(&ticks, millis);
}

uint32_t pageserve_kit_idle(void) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    return port.ops->idle_ms(port.self);
}
