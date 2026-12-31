#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/vault.h"

enum { KEYPAGE_START_BYTES = 128, KEYPAGE_RUN_MS = 500 };

static const char KEYPAGE_ADDRESS[] = "https://keys.example.org/keys";
static const char KEYPAGE_VALUE[] = "zz-invented-value-for-alpha-01";
static const char KEYPAGE_NO_LINES[] = "";

static char keypage_run[KEYSERVE_RUN_SIGNS + 1];
static char keypage_start[KEYPAGE_START_BYTES];

static bool address_is(const char *text) {
    return core_str_eq((core_str_t){vault_book.address, vault_book.address_len}, core_str_from_cstr(text));
}

static bool credentials_become(const char *lines) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_SECRETS);
    static char text[1024];
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    int wrote = snprintf(text, sizeof text, "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\n%s", (int)issuer.len, issuer.ptr,
                         (int)audience.len, audience.ptr, lines);
    if (wrote <= 0 || (size_t)wrote >= sizeof text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){text, (size_t)wrote}, 0600) == PORTS_KFS_OK;
}

static bool served(void) {
    return vault_ready(vault_lines) && vault_started() && vault_connector_answers();
}

static bool again(void) {
    fix_sim.client_count = 0;
    return hostsim_stop(&fix_sim) == ROOT_EXIT_OK && vault_started();
}

static uint32_t put_value(uint32_t change) {
    int wrote;
    if (!vault_run_read(keypage_run, sizeof keypage_run)) return 0;
    wrote = snprintf(keypage_start, sizeof keypage_start, "PUT /keys/%s/1/%u", keypage_run, (unsigned)change);
    if (wrote <= 0 || (size_t)wrote >= sizeof keypage_start) return 0;
    return vault_request(keypage_start, "wrong_audience", core_str_from_cstr(KEYPAGE_VALUE));
}

static bool value_in_use(void) {
    core_str_t found = secrets_for_host(&fix_sim.memory.store, core_str_from_cstr("ALPHA_KEY"), core_str_from_cstr("api.alpha.example"));
    return core_str_eq(found, core_str_from_cstr(KEYPAGE_VALUE));
}

static void t_the_page_answers_an_owner_on_its_own_port(ctest_t *test) {
    CHECK(test, served());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "serving keys on http://127.0.0.1:18100/keys"), 1);
    CHECK_EQ_U64(test, fix_sim.memory.loop.config.driver_count, 9);
    CHECK_EQ_U64(test, vault_get("GET /keys", "wrong_audience"), 200);
    CHECK_EQ_U64(test, vault_get("GET /keys/app.js", "wrong_audience"), 200);
    CHECK_EQ_U64(test, vault_get("GET /keys/app.css", "wrong_audience"), 200);
    CHECK_EQ_U64(test, vault_get("GET /keys/list", "wrong_audience"), 200);
    CHECK(test, vault_connector_answers());
}

static void t_a_token_of_the_connector_does_not_open_the_page(ctest_t *test) {
    CHECK(test, served());
    CHECK_EQ_U64(test, vault_get("GET /keys", "caller01"), 401);
    CHECK_EQ_U64(test, vault_get("GET /keys/list", "caller01"), 401);
}

static void t_a_set_key_is_in_use_at_once_and_after_a_restart(ctest_t *test) {
    uint32_t client;
    CHECK(test, served());
    client = put_value(0);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, KEYPAGE_RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, vault_status(client), 200);
    CHECK(test, value_in_use());
    CHECK_EQ_U64(test, vault_book.change, 1);
    CHECK(test, again());
    CHECK(test, value_in_use());
    CHECK_EQ_U64(test, vault_book.changes, 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, KEYPAGE_VALUE), 0);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

static void t_a_set_key_stays_in_use_when_another_line_goes_bad(ctest_t *test) {
    CHECK(test, served() && put_value(0) != 0);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, KEYPAGE_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, credentials_become("KEYS_DIR=/srv/hostsim-keys\nKEYS_PORT=bad\n"));
    CHECK(test, again());
    CHECK(test, value_in_use());
    CHECK_EQ_U64(test, fix_sim.keys_port, 0);
    CHECK_EQ_U64(test, vault_book.address_len, 0);
}

static void t_the_address_is_told_once(ctest_t *test) {
    CHECK(test, served());
    CHECK(test, address_is(KEYPAGE_ADDRESS));
    CHECK(test, again());
    CHECK_EQ_U64(test, vault_book.pages, 1);
}

static void t_the_address_is_taken_back_without_the_lines(ctest_t *test) {
    CHECK(test, served());
    CHECK(test, credentials_become(KEYPAGE_NO_LINES) && again());
    CHECK_EQ_U64(test, vault_book.pages, 2);
    CHECK(test, address_is(""));
    CHECK(test, again());
    CHECK_EQ_U64(test, vault_book.pages, 2);
    CHECK(test, vault_connector_answers());
    CHECK(test, credentials_become(vault_lines) && again());
    CHECK(test, address_is(KEYPAGE_ADDRESS));
}

static void t_the_address_is_taken_back_when_the_port_is_taken(ctest_t *test) {
    CHECK(test, served());
    fix_sim.keys_port_in_use = true;
    CHECK(test, again());
    CHECK(test, address_is(""));
    CHECK_EQ_U64(test, vault_book.pages, 2);
}

static void t_the_address_waits_for_room_on_the_disk(ctest_t *test) {
    CHECK(test, served() && credentials_become(KEYPAGE_NO_LINES));
    fix_sim.client_count = 0;
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    hostsim_room(&fix_sim, hostsim_push_mark(&fix_root) - 1u);
    CHECK(test, vault_started());
    CHECK(test, address_is(KEYPAGE_ADDRESS));
    hostsim_room_back(&fix_sim);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 5000), HOSTSIM_RUNNING);
    CHECK(test, address_is(""));
}

static void t_a_damaged_book_answers_503_and_stops_nobody(ctest_t *test) {
    CHECK(test, vault_ready(vault_lines) && vault_put("keys.book", "zzdamaged"));
    CHECK(test, vault_started() && vault_connector_answers());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: the key book is damaged"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "zzdamaged"), 0);
    CHECK_EQ_U64(test, vault_get("GET /keys", "wrong_audience"), 200);
    CHECK_EQ_U64(test, vault_get("GET /keys/list", "wrong_audience"), 503);
    CHECK_EQ_U64(test, vault_book.changes, 0);
}

static bool server_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&fix_sim.memory.keys.server;
    for (size_t index = 0; index < sizeof fix_sim.memory.keys.server; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static const keyserve_events_ops *saved_events_ops;

static uint32_t page_only_changed(const keyserve_news *news, unsigned char *bytes, uint32_t capacity) {
    return saved_events_ops->changed(news, bytes, capacity);
}

static uint32_t page_only_write(core_str_t address, unsigned char *bytes, uint32_t capacity) {
    return saved_events_ops->page(address, bytes, capacity);
}

static bool page_only(uint16_t kind, const unsigned char *bytes, uint32_t len) {
    return kind == VAULT_PAGE && bytes != NULL && len >= sizeof(vault_page);
}

static const keyserve_events_ops page_only_events_ops = {
    .changed = page_only_changed, .page = page_only_write, .valid = page_only};

static void t_an_event_the_check_refuses_leaves_the_key_as_it_was(ctest_t *test) {
    root_key_page whole = vault_plan;
    uint32_t client;
    saved_events_ops = whole.events.ops;
    vault_plan.events.ops = &page_only_events_ops;
    CHECK(test, served());
    client = put_value(0);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, KEYPAGE_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, vault_status(client) >= 400);
    CHECK(test, !value_in_use());
    CHECK_EQ_U64(test, vault_book.changes, 0);
    CHECK(test, vault_connector_answers());
    vault_plan = whole;
}

static bool server_holds(const char *text) {
    core_str_t memory = {(const char *)&fix_sim.memory.keys.server, sizeof fix_sim.memory.keys.server};
    return core_str_find(memory, core_str_from_cstr(text)) != CORE_NPOS;
}

static void t_a_stop_in_the_middle_of_a_value_leaves_no_byte_of_it(ctest_t *test) {
    hostsim_client *client;
    CHECK(test, served());
    client = &fix_sim.clients[put_value(0) - 1u];
    client->request_len -= 4u;
    client->chunks[0].end -= 4u;
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, KEYPAGE_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, client->accepted && !client->closed && client->answer_len == 0);
    CHECK(test, server_holds("zz-invented-value"));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, server_zero());
    CHECK_EQ_U64(test, fix_sim.keys_port, 0);
}

CTEST_SUITE("hostsim_keypage",
            {"the_page_answers_an_owner_on_its_own_port", t_the_page_answers_an_owner_on_its_own_port},
            {"a_token_of_the_connector_does_not_open_the_page", t_a_token_of_the_connector_does_not_open_the_page},
            {"a_set_key_is_in_use_at_once_and_after_a_restart", t_a_set_key_is_in_use_at_once_and_after_a_restart},
            {"a_set_key_stays_in_use_when_another_line_goes_bad", t_a_set_key_stays_in_use_when_another_line_goes_bad},
            {"the_address_is_told_once", t_the_address_is_told_once},
            {"the_address_is_taken_back_without_the_lines", t_the_address_is_taken_back_without_the_lines},
            {"the_address_is_taken_back_when_the_port_is_taken", t_the_address_is_taken_back_when_the_port_is_taken},
            {"the_address_waits_for_room_on_the_disk", t_the_address_waits_for_room_on_the_disk},
            {"a_damaged_book_answers_503_and_stops_nobody", t_a_damaged_book_answers_503_and_stops_nobody},
            {"an_event_the_check_refuses_leaves_the_key_as_it_was", t_an_event_the_check_refuses_leaves_the_key_as_it_was},
            {"a_stop_in_the_middle_of_a_value_leaves_no_byte_of_it", t_a_stop_in_the_middle_of_a_value_leaves_no_byte_of_it})
