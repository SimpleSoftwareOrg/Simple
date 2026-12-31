#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/sim/hostsim/tests/vault.h"
#include "lib/sim/testfit/testfit.h"

enum { VAULT_CREDENTIALS_BYTES = 2048, VAULT_REQUEST_BYTES = 8192, VAULT_SETTLE_MS = 500, VAULT_KEYS_WAIT_MS = 120000 };

vault_state vault_book;

const char vault_lines[] = "KEYS_DIR=/srv/hostsim-keys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\n"
                           "KEYS_AUDIENCE=0b8c7d6e5f4a39281706f5e4d3c2b1a0\n";

static char vault_credentials[VAULT_CREDENTIALS_BYTES];
static char vault_text[VAULT_REQUEST_BYTES];

static const ev_field vault_changed_fields[] = {
    {.name = "at_utc", .scalar = EV_I64, .offset = offsetof(vault_changed, at_utc), .count = 1},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(vault_changed, change), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(vault_changed, person), .count = 1},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(vault_changed, number), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "action", .scalar = EV_U32, .offset = offsetof(vault_changed, action), .count = 1},
};

static const ev_entry vault_changed_entry = {.name = "keep.changed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                             .fixed_bytes = sizeof(vault_changed), .fields = vault_changed_fields,
                                             .field_count = sizeof vault_changed_fields / sizeof vault_changed_fields[0]};

static const ev_field vault_page_fields[] = {
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(vault_page, address_bytes), .count = 1,
     .bounded = true, .low = 0, .high = VAULT_ADDRESS_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(vault_page, reserved), .count = 6},
};

static const ev_entry vault_page_entry = {.name = "keep.page", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = sizeof(vault_page), .fields = vault_page_fields,
                                          .field_count = sizeof vault_page_fields / sizeof vault_page_fields[0],
                                          .tail = EV_TAIL_TEXT, .tail_max_bytes = VAULT_ADDRESS_BYTES};

static const ev_entry *const vault_entries[] = {&vault_changed_entry, &vault_page_entry};
static const ev_catalog vault_catalog = {.name = "vault.keep", .scope = 1, .entries = vault_entries, .entry_count = 2};

static void vault_fold(void *state, const ev_head *head, const unsigned char *payload) {
    vault_state *book = state;
    vault_page page;
    vault_changed news;
    if (head->kind == VAULT_CHANGED) {
        memcpy(&news, payload, sizeof news);
        book->change = news.change;
        book->changes++;
        return;
    }
    memcpy(&page, payload, sizeof page);
    memset(book->address, 0, sizeof book->address);
    if (page.address_bytes > 0) memcpy(book->address, payload + sizeof page, page.address_bytes);
    book->address_len = page.address_bytes;
    book->pages++;
}

static const ev_fold vault_folds[] = {
    {.kind = VAULT_CHANGED, .least = sizeof(vault_changed), .entry = &vault_changed_entry, .fold = vault_fold},
    {.kind = VAULT_PAGE, .least = sizeof(vault_page), .entry = &vault_page_entry, .fold = vault_fold}};
static const ev_selector vault_selectors[] = {
    {.name = "keep.state", .offset = 0, .bytes = sizeof(vault_state), .folds = vault_folds, .fold_count = 2}};
static const ev_module vault_module = {.name = "keep.vault", .selectors = vault_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(vault_state)};
static const ev_instance vault_instances[] = {{.module = &vault_module, .state = &vault_book, .state_bytes = sizeof vault_book}};
static const ev_subsystem vault_subsystems[] = {{.name = "keep", .catalog = &vault_catalog, .instances = vault_instances, .instance_count = 1}};
static const ev_kind_ref vault_inputs[] = {{.kind = VAULT_CHANGED, .entry = &vault_changed_entry}, {.kind = VAULT_PAGE, .entry = &vault_page_entry}};
static const ev_system vault_system = {.name = "vault", .subsystems = vault_subsystems, .subsystem_count = 1, .inputs = vault_inputs,
                                       .input_count = 2, .step_bytes = FIX_STEP_BYTES, .inbox_bytes = FIX_INBOX_BYTES,
                                       .inbox_inputs = FIX_INBOX_INPUTS};
static const ev_system *vault_systems[2];
static ev_application vault_application = {.name = "vaultfix", .systems = vault_systems, .system_count = 2};

static uint32_t vault_owner(const void *context, core_str_t email) {
    (void)context;
    return core_str_eq(email, core_str_from_cstr("caller01@example.org")) ? 7u : 0u;
}

static uint32_t vault_known(const void *context, uint32_t number) {
    (void)context;
    return number == 1u ? vault_book.change : 0u;
}

static core_str_t vault_address(const void *context) {
    (void)context;
    return (core_str_t){vault_book.address, vault_book.address_len};
}

static uint32_t vault_changed_write(const keyserve_news *news, unsigned char *bytes, uint32_t capacity) {
    vault_changed event = {.at_utc = news->at_utc, .change = news->change, .person = news->person, .number = news->number,
                           .action = (uint32_t)news->action};
    if (capacity < sizeof event) return 0;
    memcpy(bytes, &event, sizeof event);
    return sizeof event;
}

static uint32_t vault_page_write(core_str_t address, unsigned char *bytes, uint32_t capacity) {
    vault_page event = {.address_bytes = 0};
    if (address.len > VAULT_ADDRESS_BYTES || capacity < sizeof event + address.len) return 0;
    event.address_bytes = address.len & UINT16_MAX;
    memcpy(bytes, &event, sizeof event);
    if (address.len > 0) memcpy(bytes + sizeof event, address.ptr, address.len);
    return (sizeof event + address.len) & UINT32_MAX;
}

static bool vault_valid(uint16_t kind, const unsigned char *bytes, uint32_t len) {
    const ev_entry *entry = kind == VAULT_CHANGED ? &vault_changed_entry : &vault_page_entry;
    return evcat_layout(entry, bytes, len) == EVCAT_VALID && evcat_values(entry, bytes, len) == EVCAT_VALID;
}

static const keybook_rule vault_rules[] = {{.number = 1, .host_count = 1, .form = KEYBOOK_FORM_LONG_KEY, .account = KEYBOOK_ACCOUNT_TEST,
                                            .name = "ALPHA_KEY", .hosts = {"api.alpha.example"}, .service = "Alpha",
                                            .title = "Alpha key", .hint = "from Alpha"}};

static const keybook_rule *vault_rules_of(size_t *count) {
    *count = sizeof vault_rules / sizeof vault_rules[0];
    return vault_rules;
}

static const unsigned char vault_html[] = "<!doctype html><title>Vault</title>";
static const unsigned char vault_script[] = "'use strict';";
static const unsigned char vault_style[] = "body{margin:0}";

static const keyserve_asks_ops vault_asks_ops = {
    .owner = vault_owner, .known = vault_known, .page = vault_address};

static const keyserve_events_ops vault_events_ops = {
    .changed = vault_changed_write, .page = vault_page_write, .valid = vault_valid};

root_key_page vault_plan = {
    .rules = vault_rules_of,
    .asks = {.context = NULL, .ops = &vault_asks_ops},
    .events = {.system = VAULT_SYSTEM, .changed_kind = VAULT_CHANGED, .page_kind = VAULT_PAGE, .ops = &vault_events_ops},
    .page = {vault_html, sizeof vault_html - 1u}, .script = {vault_script, sizeof vault_script - 1u},
    .style = {vault_style, sizeof vault_style - 1u}};

static bool vault_credentials_write(const char *lines) {
    core_buf_t text;
    if (!core_buf_init(&text, vault_credentials, sizeof vault_credentials - 1u)) return false;
    memset(vault_credentials, 0, sizeof vault_credentials);
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\n"));
    core_buf_put_str(&text, core_str_from_cstr(lines));
    return !core_buf_overflow(&text);
}

bool vault_put(const char *name, const char *text) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_KEYS);
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){text, strlen(text)}, 0600) == PORTS_KFS_OK;
}

bool vault_has(const char *name) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_KEYS);
    size_t len = 0;
    return files.ops->read_at(files.ctx, core_str_from_cstr(name), (ports_kfs_window_t){0, NULL, 0}, &len) == PORTS_KFS_OK;
}

bool vault_drop(const char *name) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_KEYS);
    return files.ops->remove(files.ctx, core_str_from_cstr(name)) == PORTS_KFS_OK;
}

bool vault_silent(void) {
    const secrets *store = &fix_sim.memory.store;
    core_str_t host = core_str_from_cstr("api.alpha.example");
    return secrets_for_host(store, core_str_from_cstr("ALPHA_KEY"), host).len == 0 && secrets_for_host_at(store, host, 0).len == 0;
}

bool vault_ready(const char *lines) {
    hostsim_config given = {.credentials = vault_credentials};
    vault_systems[0] = fix_application.systems[0];
    vault_systems[VAULT_SYSTEM] = &vault_system;
    fix_served = &vault_application;
    if (!vault_credentials_write(lines) || !fix_init_with(&given)) return false;
    fix_root.key_page = &vault_plan;
    if (lines[0] != '\0' && !vault_put("keys.new", "")) return false;
    return hostsim_serve_keys(&fix_sim) != 0;
}

bool vault_started(void) {
    if (fix_start() != HOSTSIM_RUNNING) return false;
    return hostsim_run_for(&fix_sim, VAULT_SETTLE_MS) == HOSTSIM_RUNNING;
}

bool vault_connector_answers(void) {
    uint32_t client = fix_call(hostsim_now(&fix_sim), NULL);
    if (hostsim_run_for(&fix_sim, VAULT_SETTLE_MS) != HOSTSIM_RUNNING || !fix_answer_has(client, "present 0")) return false;
    if (fix_keys() == NULL || (fix_keys()->age_known == 0 && hostsim_run_for(&fix_sim, VAULT_KEYS_WAIT_MS) != HOSTSIM_RUNNING)) return false;
    client = fix_call(hostsim_now(&fix_sim), "caller01");
    return hostsim_run_for(&fix_sim, VAULT_SETTLE_MS) == HOSTSIM_RUNNING && fix_answer_has(client, "present 1 verdict 00 email caller01@example.org");
}

static bool vault_reads(const char *start) {
    return core_str_starts_with(core_str_from_cstr(start), core_str_from_cstr("GET "));
}

uint32_t vault_request(const char *start, const char *token_name, core_str_t body) {
    core_buf_t text;
    uint32_t client;
    if (!core_buf_init(&text, vault_text, sizeof vault_text)) return 0;
    core_buf_put_str(&text, core_str_from_cstr(start));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\nHost: keys.example.org\r\nSec-Fetch-Site: same-origin\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token(token_name));
    if (!vault_reads(start)) {
        core_buf_put_str(&text, core_str_from_cstr("\r\nOrigin: https://keys.example.org\r\nContent-Type: text/plain\r\nContent-Length: "));
        core_buf_put_u64(&text, body.len);
    }
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, body);
    if (core_buf_overflow(&text)) return 0;
    client = hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), vault_text, testfit_u32(core_buf_len(&text)));
    return hostsim_client_keys(&fix_sim, client) ? client : 0;
}

uint16_t vault_status(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&fix_sim, client);
    uint64_t status = 0;
    if (answer.len < 12 || !core_str_starts_with(answer, core_str_from_cstr("HTTP/1.1 "))) return 0;
    if (!core_parse_u64((core_str_t){answer.ptr + 9, 3}, &status)) return 0;
    return testfit_u16(status);
}

uint16_t vault_get(const char *path, const char *token_name) {
    uint32_t client = vault_request(path, token_name, (core_str_t){NULL, 0});
    if (client == 0 || hostsim_run_for(&fix_sim, VAULT_SETTLE_MS) != HOSTSIM_RUNNING) return 0;
    return vault_status(client);
}

bool vault_run_read(char *run, size_t capacity) {
    static const char marker[] = "\"run\":\"";
    core_str_t body;
    size_t start;
    if (vault_get("GET /keys/list", "wrong_audience") != 200) return false;
    body = hostsim_body_of(&fix_sim, fix_sim.client_count);
    start = core_str_find(body, core_str_from_cstr(marker));
    if (start == CORE_NPOS || body.len - start < sizeof marker - 1u + KEYSERVE_RUN_SIGNS || capacity <= KEYSERVE_RUN_SIGNS) return false;
    memcpy(run, body.ptr + start + sizeof marker - 1u, KEYSERVE_RUN_SIGNS);
    run[KEYSERVE_RUN_SIGNS] = '\0';
    return true;
}
