#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/drv/pageline/tests/pageline_kit.h"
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
    KIT_SEED = 17,
    KIT_REFUSALS = 16,
    KIT_GROUP_STEPS = 8,
    KIT_CLOCK_START_MS = 5000,
    KIT_KIND = EV_SCOPE_KINDS,
    KIT_TOKEN_ROOM = 2048,
    KIT_ASK_ROOM = 12288
};

typedef struct kit_note {
    uint64_t value;
} kit_note;

pageline pageline_kit_driver;
evhost pageline_kit_host;
signin_store pageline_kit_keys;
bool pageline_kit_wall_known;
pageline_kit_world pageline_kit_state;

const char pageline_kit_origin[] = "https://pages.example.org";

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
static bool lock_taken;
static kit_note noted;

static const ev_field note_fields[] = {{.name = "value", .scalar = EV_U64, .offset = 0, .count = 1}};
static const ev_entry note_entry = {.name = "kit.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(kit_note), .fields = note_fields, .field_count = 1};

static void kit_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    memcpy(state, payload, sizeof(kit_note));
}

static const ev_fold folds[] = {{.kind = KIT_KIND, .least = sizeof(kit_note), .entry = &note_entry, .fold = kit_fold}};
static const ev_selector selectors[] = {
    {.name = "kit.noted", .offset = 0, .bytes = sizeof(kit_note), .folds = folds, .fold_count = 1}};
static const ev_module module = {.name = "kit.keeper", .selectors = selectors, .selector_count = 1,
                                 .state_bytes = sizeof(kit_note)};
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

static ports_lock_err_t kit_lock(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_taken) return PORTS_LOCK_E_BUSY;
    lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t kit_unlock(void *context) {
    (void)context;
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool kit_locked(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {.acquire = kit_lock, .release = kit_unlock, .held = kit_locked};

static ports_wall_err_t kit_wall(void *context, ports_wall_time_t *out) {
    (void)context;
    if (!pageline_kit_wall_known) return PORTS_WALL_E_UNSYNCED;
    return simclock_wall_now(&ticks, out);
}

static const ports_wall_ops_t wall_ops = {.now_utc = kit_wall};

static bool kit_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static const signin_store *kit_signin(void *context) {
    return context;
}

static uint32_t kit_person_number(const pageline_kit_world *world, core_str_t email) {
    uint64_t number = 0;
    size_t digits_at = sizeof "caller" - 1u;
    if (world->forced_person != 0) return world->forced_person;
    if (email.len >= digits_at + 2u && core_parse_u64((core_str_t){email.ptr + digits_at, 2u}, &number)) {
        return core_at_most_u32(number, UINT32_MAX);
    }
    return 1u;
}

enum { PAGELINE_KIT_STANDINGS = PAGELINE_PAUSED + 1 };

static const pageline_standing kit_standings[PAGELINE_KIT_STANDINGS] = {PAGELINE_NOBODY, PAGELINE_KNOWN, PAGELINE_LEFT, PAGELINE_PAUSED};

static pageline_person kit_person(void *context, core_str_t email) {
    pageline_kit_world *world = context;
    uint32_t number = kit_person_number(world, email);
    uint32_t standing = world->default_standing;
    world->person_calls++;
    memset(world->last_email, 0, sizeof world->last_email);
    world->last_email_len = core_at_most_u16(email.len, sizeof world->last_email);
    if (world->last_email_len > 0) memcpy(world->last_email, email.ptr, world->last_email_len);
    if (number < PAGELINE_KIT_PERSONS && world->per_person_standing[number] != 0) standing = world->per_person_standing[number] - 1u;
    return (pageline_person){.number = number, .standing = standing < PAGELINE_KIT_STANDINGS ? kit_standings[standing] : PAGELINE_NOBODY};
}

static uint64_t kit_mark(void *context) {
    pageline_kit_world *world = context;
    world->mark_calls++;
    return world->mark;
}

static pageline_state kit_state_of(void *context, pageline_person person, core_str_t address, uint64_t since_mark) {
    pageline_kit_world *world = context;
    world->state_calls++;
    world->state_calls_turn++;
    for (uint32_t index = 0; index < PAGELINE_KIT_PAGES; index++) {
        const pageline_kit_page_rule *rule = &world->rules[index];
        if (!rule->used || rule->address_len != address.len) continue;
        if (rule->person_number != 0 && rule->person_number != person.number) continue;
        if (memcmp(rule->address, address.ptr, address.len) != 0) continue;
        if (rule->gone) return PAGELINE_PAGE_GONE;
        return rule->changed_at > since_mark ? PAGELINE_PAGE_CHANGED : PAGELINE_PAGE_SAME;
    }
    return PAGELINE_PAGE_SAME;
}

static bool kit_me(void *context, pageline_person person, core_buf_t *signs) {
    const pageline_kit_world *world = context;
    if (world->signs == NULL) return false;
    core_buf_put_str(signs, core_str_from_cstr(world->signs));
    core_buf_put_u64(signs, person.number);
    return true;
}

static const pageline_asks_ops kit_asks_ops = {.person = kit_person, .mark = kit_mark, .state = kit_state_of, .signs = kit_me};

static evhost_config kit_host_config(void) {
    evhost_config config = {.application = &application, .files = simfs_port(&disk), .guard = &guard,
                            .wall = simclock_wall_port(&ticks), .random = simrng_port(&rng), .check_states = true};
    config.file_name = core_str_from_cstr("events");
    config.lock = (ports_lock_t){.ops = &lock_ops};
    config.lock_key = core_str_from_cstr("events.lock");
    config.outlet = (evhost_outlet){.deliver = kit_deliver};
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

static bool kit_keys_load(void) {
    static unsigned char room[KEYSET_SCRATCH_BYTES];
    keyset_doc_stats_t stats;
    keyset_scratch_t parsing = {.bytes = room, .cap = sizeof room};
    core_str_t host = hostsim_issuer_host();
    memset(&pageline_kit_keys, 0, sizeof pageline_kit_keys);
    if (host.len == 0 || host.len > sizeof pageline_kit_keys.issuer) return false;
    memcpy(pageline_kit_keys.issuer, host.ptr, host.len);
    memcpy(&pageline_kit_keys.issuer_bytes, &host.len, sizeof pageline_kit_keys.issuer_bytes);
    pageline_kit_keys.age_known = 1;
    return keyset_parse_doc(hostsim_jwks(), parsing, &pageline_kit_keys.store, &stats) == KEYSET_OK;
}

static pageline_config kit_driver_config(uint32_t max_lines) {
    pageline_config config = {.host = &pageline_kit_host, .listener = &listener, .mono = simclock_port(&ticks),
                              .wall = {.ops = &wall_ops}, .max_lines = max_lines};
    config.signin.site.origin = core_str_from_cstr(pageline_kit_origin);
    config.signin.site.token.issuer = hostsim_setting("issuer");
    config.signin.site.token.audience = hostsim_setting("page_audience");
    config.signin.context = &pageline_kit_keys;
    config.signin.keys = kit_signin;
    config.asks = (pageline_asks){.context = &pageline_kit_state, .ops = &kit_asks_ops};
    return config;
}

static bool kit_world_reset(void) {
    if (!simfs_init(&disk, (simfs_storage){disk_storage, sizeof disk_storage}, KIT_FILES, KIT_DATA)) return false;
    simclock_init(&ticks, KIT_CLOCK_START_MS);
    simclock_wall_set(&ticks, PAGELINE_KIT_NOW, 0);
    simrng_seed(&rng, KIT_SEED);
    guard.poisoned = false;
    pageline_kit_wall_known = true;
    memset(&pageline_kit_state, 0, sizeof pageline_kit_state);
    pageline_kit_state.default_standing = PAGELINE_KNOWN;
    pageline_kit_state.mark = 1;
    pageline_kit_net_reset();
    return kit_keys_load();
}

static bool kit_driver_open(uint32_t max_lines) {
    static pageline_config config;
    uint16_t port = 0;
    config = kit_driver_config(max_lines);
    if (!plis_init(&listener, pageline_kit_net(), NULL)) return false;
    return pageline_init(&pageline_kit_driver, &config) && pageline_listen(&pageline_kit_driver, &port) && port != 0;
}

static bool kit_host_open(void) {
    static evhost_config hosting;
    hosting = kit_host_config();
    memset(memory, 0, sizeof memory);
    memset(&pageline_kit_host, 0, sizeof pageline_kit_host);
    return evhost_open(&pageline_kit_host, &hosting, NULL) == EVHOST_OK;
}

bool pageline_kit_start_capped(uint32_t max_lines) {
    lock_taken = false;
    if (!kit_world_reset() || !kit_host_open() || !kit_driver_open(max_lines)) return false;
    pageline_kit_turns(1);
    return true;
}

bool pageline_kit_start(void) {
    return pageline_kit_start_capped(PAGELINE_LINES);
}

bool pageline_kit_restart(void) {
    evhost_close(&pageline_kit_host);
    return kit_host_open();
}

static void kit_run(const drv *port, const drv_turn *turn) {
    port->ops->turn(port->self, turn);
}

static uint32_t kit_idle_of(const drv *port) {
    return port->ops->idle_ms(port->self);
}

void pageline_kit_turn(uint32_t away_ms) {
    drv port = pageline_driver(&pageline_kit_driver);
    drv_turn turn = {.starts = evhost_starts(&pageline_kit_host), .away_ms = away_ms};
    pageline_kit_state.state_calls_turn = 0;
    kit_run(&port, &turn);
}

void pageline_kit_turns(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) pageline_kit_turn(0);
}

void pageline_kit_wait(uint64_t millis) {
    simclock_advance(&ticks, millis);
}

void pageline_kit_wall_set(int64_t seconds) {
    simclock_wall_set(&ticks, seconds, 0);
}

uint32_t pageline_kit_idle(void) {
    drv port = pageline_driver(&pageline_kit_driver);
    return kit_idle_of(&port);
}

const char *pageline_kit_token(const char *name) {
    static char texts[4][KIT_TOKEN_ROOM];
    static uint32_t next;
    core_str_t token = hostsim_token(name);
    char *text = texts[next];
    if (token.len == 0 || token.len >= KIT_TOKEN_ROOM) return NULL;
    next = (next + 1u) % 4u;
    memcpy(text, token.ptr, token.len);
    text[token.len] = 0;
    return text;
}

pageline_kit_ask pageline_kit_upgrade(const char *token_name) {
    return (pageline_kit_ask){.method = "GET",
                              .target = "/live",
                              .host = "pages.example.org",
                              .origin = pageline_kit_origin,
                              .fetch_site = NULL,
                              .token = token_name == NULL ? NULL : pageline_kit_token(token_name),
                              .upgrade = "websocket",
                              .connection = "Upgrade",
                              .version = "13",
                              .key = "dGhlIHNhbXBsZSBub25jZQ==",
                              .extra = NULL};
}

static void kit_put_line(core_buf_t *text, const char *name, const char *value) {
    if (value == NULL) return;
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr(value));
    core_buf_put_str(text, core_str_from_cstr("\r\n"));
}

size_t pageline_kit_write_ask(const pageline_kit_ask *ask, char *out, size_t capacity) {
    core_buf_t text;
    if (!core_buf_init(&text, out, capacity)) return 0;
    core_buf_put_str(&text, core_str_from_cstr(ask->method));
    core_buf_put_char(&text, ' ');
    core_buf_put_str(&text, core_str_from_cstr(ask->target));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\n"));
    kit_put_line(&text, "Host: ", ask->host);
    kit_put_line(&text, "Origin: ", ask->origin);
    kit_put_line(&text, "Sec-Fetch-Site: ", ask->fetch_site);
    kit_put_line(&text, "Cf-Access-Jwt-Assertion: ", ask->token);
    kit_put_line(&text, "Upgrade: ", ask->upgrade);
    kit_put_line(&text, "Connection: ", ask->connection);
    kit_put_line(&text, "Sec-WebSocket-Version: ", ask->version);
    kit_put_line(&text, "Sec-WebSocket-Key: ", ask->key);
    if (ask->extra != NULL) core_buf_put_str(&text, core_str_from_cstr(ask->extra));
    core_buf_put_str(&text, core_str_from_cstr("\r\n"));
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

pageline_kit_client *pageline_kit_send(const pageline_kit_ask *ask) {
    static char built[KIT_ASK_ROOM];
    size_t len = pageline_kit_write_ask(ask, built, sizeof built);
    return len == 0 ? NULL : pageline_kit_connect(built, len);
}

pageline_kit_client *pageline_kit_open(const char *token_name) {
    pageline_kit_ask ask = pageline_kit_upgrade(token_name);
    pageline_kit_client *client = pageline_kit_send(&ask);
    pageline_kit_turns(2);
    return client;
}

pageline_kit_client *pageline_kit_greet(const char *token_name, const char *hello_json) {
    pageline_kit_client *client = pageline_kit_open(token_name);
    if (client == NULL || !pageline_kit_feed_text(client, hello_json)) return NULL;
    pageline_kit_turns(2);
    return client;
}

uint32_t pageline_kit_open_slots(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if (pageline_kit_driver.slots[index].phase != PAGELINE_FREE) count++;
    }
    return count;
}

bool pageline_kit_slots_clean(void) {
    static const pageline_slot nothing;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        const pageline_slot *slot = &pageline_kit_driver.slots[index];
        if (slot->phase != PAGELINE_FREE) return false;
        if (memcmp(slot->record.email, nothing.record.email, sizeof slot->record.email) != 0) return false;
        if (memcmp(slot->record.pages, nothing.record.pages, sizeof slot->record.pages) != 0) return false;
        if (memcmp(slot->in_buf, nothing.in_buf, sizeof slot->in_buf) != 0) return false;
        if (memcmp(slot->out_buf, nothing.out_buf, sizeof slot->out_buf) != 0) return false;
    }
    return true;
}

static bool kit_rule_is(const pageline_kit_page_rule *rule, uint32_t person_number, core_str_t address) {
    if (!rule->used || rule->person_number != person_number || rule->address_len != address.len) return false;
    return memcmp(rule->address, address.ptr, address.len) == 0;
}

static pageline_kit_page_rule *kit_rule_for(uint32_t person_number, core_str_t address) {
    pageline_kit_page_rule *free_rule = NULL;
    for (uint32_t index = 0; index < PAGELINE_KIT_PAGES; index++) {
        pageline_kit_page_rule *rule = &pageline_kit_state.rules[index];
        if (kit_rule_is(rule, person_number, address)) return rule;
        if (!rule->used && free_rule == NULL) free_rule = rule;
    }
    return free_rule;
}

void pageline_kit_set_person_page(uint32_t person_number, const char *address, uint64_t changed_at, bool gone) {
    core_str_t wanted = core_str_from_cstr(address);
    pageline_kit_page_rule *rule = kit_rule_for(person_number, wanted);
    if (rule == NULL) return;
    rule->used = true;
    rule->person_number = person_number;
    rule->address_len = wanted.len;
    memcpy(rule->address, address, wanted.len);
    rule->changed_at = changed_at;
    rule->gone = gone;
}

void pageline_kit_set_page(const char *address, uint64_t changed_at, bool gone) {
    pageline_kit_set_person_page(0, address, changed_at, gone);
}
