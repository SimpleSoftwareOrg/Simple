#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/vault.h"

enum { KEYLINES_MOST = 32 };

typedef struct keylines_case {
    const char *lines;
    const char *said;
    bool book;
} keylines_case;

static const keylines_case KEYLINES_CASES[] = {
    {"KEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zzpage\n", "lacks KEYS_DIR", false},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zzpage\n", "lacks KEYS_PORT", true},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_PORT=18100\nKEYS_AUDIENCE=zzpage\n", "lacks KEYS_ORIGIN", true},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\n", "lacks KEYS_AUDIENCE", true},
    {"KEYS_DIR=/srv/hostsim/zzkeys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zzpage\n", "KEYS_DIR must be", false},
    {"KEYS_DIR=zzkeys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zzpage\n", "KEYS_DIR must be", false},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_PORT=8080\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zzpage\n", "KEYS_PORT must be", true},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_PORT=zz\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zzpage\n", "KEYS_PORT must be", true},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_PORT=18100\nKEYS_ORIGIN=http://zz.example.org\nKEYS_AUDIENCE=zzpage\n", "KEYS_ORIGIN must be", true},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zz page\n", "KEYS_AUDIENCE must be", true},
    {"KEYS_DIR=/srv/zzkeys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=3a9f0c71d2e84b65a0f1c3d5e7b92864\n",
     "KEYS_AUDIENCE must differ from ACCESS_AUDIENCE", true},
};

static const char KEYLINES_SILENT[] = "have no value now, also not from the credentials file";

static char kept[KEYLINES_MOST][HOSTSIM_LINE_BYTES];
static uint32_t kept_count;
static uint64_t kept_ms;

static uint32_t errors_said(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < hostsim_line_count(&fix_sim); index++) {
        if (hostsim_line_at(&fix_sim, index)->error) found++;
    }
    return found;
}

static void check_no_page(ctest_t *test) {
    uint32_t client = vault_request("GET /keys", "wrong_audience", (core_str_t){NULL, 0});
    CHECK(test, vault_connector_answers());
    CHECK_EQ_U64(test, hostsim_answer_of(&fix_sim, client).len, 0);
    CHECK_EQ_U64(test, fix_sim.keys_port, 0);
    CHECK_EQ_U64(test, vault_book.pages, 0);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "serving keys"), 0);
}

static void check_case(ctest_t *test, const keylines_case *line) {
    CHECK(test, vault_ready(line->lines));
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, errors_said(), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, KEYLINES_SILENT), line->book ? 0 : 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: no key page: "), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, line->said), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "zz"), 0);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "example.org"), 0);
    CHECK_EQ_U64(test, fix_sim.memory.store.keys.state == SECRETS_BOOK_READY, line->book);
    check_no_page(test);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_a_missing_or_bad_line_is_named_and_the_server_runs_on(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof KEYLINES_CASES / sizeof KEYLINES_CASES[0]; index++) {
        check_case(test, &KEYLINES_CASES[index]);
    }
}

static void keep_lines(void) {
    kept_count = hostsim_line_count(&fix_sim);
    kept_ms = hostsim_now(&fix_sim);
    for (uint32_t index = 0; index < kept_count && index < KEYLINES_MOST; index++) {
        memcpy(kept[index], hostsim_line_at(&fix_sim, index)->text, HOSTSIM_LINE_BYTES);
    }
}

static void check_kept_lines(ctest_t *test) {
    CHECK_EQ_U64(test, hostsim_line_count(&fix_sim), kept_count);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim), kept_ms);
    for (uint32_t index = 0; index < kept_count && index < KEYLINES_MOST; index++) {
        CHECK(test, strcmp(kept[index], hostsim_line_at(&fix_sim, index)->text) == 0);
    }
}

static void t_without_the_lines_nothing_changes(ctest_t *test) {
    CHECK(test, vault_ready(""));
    fix_root.key_page = NULL;
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    keep_lines();
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, vault_ready(""));
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    check_kept_lines(test);
    CHECK_EQ_U64(test, errors_said(), 0);
    CHECK_EQ_U64(test, fix_sim.memory.loop.config.driver_count, 8);
    CHECK_EQ_U64(test, fix_sim.memory.store.keys.state, SECRETS_BOOK_CLOSED);
    CHECK(test, fix_sim.memory.keys.files.ops == NULL);
    check_no_page(test);
}

static void t_a_program_without_a_page_ignores_the_lines(ctest_t *test) {
    CHECK(test, vault_ready(vault_lines));
    fix_root.key_page = NULL;
    CHECK(test, vault_drop("keys.new") && vault_started());
    CHECK_EQ_U64(test, errors_said(), 0);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "key"), 0);
    check_no_page(test);
}

static const keybook_rule keylines_bots[] = {
    {.number = 1, .host_count = 1, .form = KEYBOOK_FORM_BOT_TOKEN, .account = KEYBOOK_ACCOUNT_LIVE, .name = "BOT_LIVE",
     .hosts = {"api.alpha.example"}, .service = "Alpha", .title = "Bot", .hint = "from Alpha"},
    {.number = 2, .host_count = 1, .form = KEYBOOK_FORM_BOT_TOKEN, .account = KEYBOOK_ACCOUNT_STAFF, .name = "BOT_STAFF",
     .hosts = {"api.alpha.example"}, .service = "Alpha", .title = "Bot", .hint = "from Alpha"}};

static const keybook_rule *keylines_bots_of(size_t *count) {
    *count = sizeof keylines_bots / sizeof keylines_bots[0];
    return keylines_bots;
}

static core_str_t keylines_given(const char *name) {
    return secrets_for_host(&fix_sim.memory.store, core_str_from_cstr(name), core_str_from_cstr("api.alpha.example"));
}

static void check_bots(ctest_t *test, const char *lines, uint64_t staff_bytes) {
    const keybook_rule *(*usual)(size_t *count) = vault_plan.rules;
    vault_plan.rules = keylines_bots_of;
    CHECK(test, vault_ready(lines));
    CHECK(test, vault_started());
    vault_plan.rules = usual;
    CHECK_EQ_U64(test, errors_said(), 0);
    CHECK_EQ_U64(test, keylines_given("BOT_LIVE").len, 41);
    CHECK_EQ_U64(test, keylines_given("BOT_STAFF").len, staff_bytes);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "765432"), 0);
    CHECK(test, vault_connector_answers());
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_two_equal_bots_in_the_file_silence_only_the_staff_bot(ctest_t *test) {
    check_bots(test, "BOT_LIVE=765432:fakefakefakefakefakefakefakefake01\nBOT_LIVE_HOSTS=api.alpha.example\n"
                     "BOT_STAFF=765432:fakefakefakefakefakefakefakefake01\nBOT_STAFF_HOSTS=api.alpha.example\n", 0);
    check_bots(test, "BOT_LIVE=765432:fakefakefakefakefakefakefakefake01\nBOT_LIVE_HOSTS=api.alpha.example\n"
                     "BOT_STAFF=7654321:fakefakefakefakefakefakefakefake01\nBOT_STAFF_HOSTS=api.alpha.example\n", 42);
}

static void check_off(ctest_t *test, const char *cause) {
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, errors_said(), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, cause), 1);
    check_no_page(test);
}

static void t_a_taken_port_stops_nobody(ctest_t *test) {
    CHECK(test, vault_ready(vault_lines));
    fix_sim.keys_port_in_use = true;
    check_off(test, "hostsim: no key page: cannot listen on the port of KEYS_PORT");
}

static bool (*usual_open)(void *context, uint8_t place, const char *path, ports_kfs_t *files);
static bool path_seen;

static bool no_key_directory(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    if (place != ROOT_PLACE_KEYS) return usual_open(context, place, path, files);
    path_seen = strcmp(path, "/srv/hostsim-keys") == 0;
    return false;
}

static void t_a_directory_that_does_not_open_stops_nobody(ctest_t *test) {
    CHECK(test, vault_ready(vault_lines));
    usual_open = fix_sim.world.open;
    fix_sim.world.open = no_key_directory;
    path_seen = false;
    check_off(test, "hostsim: no key page: cannot use the directory of KEYS_DIR: it must exist, be no link, belong to the user of this "
                    "server, have mode 0700, hold no keys.book that others can use and serve no other server; the keys of that page "
                    "have no value now, also not from the credentials file; repair this and restart");
    CHECK_EQ_U64(test, fix_sim.memory.store.keys.state, SECRETS_BOOK_UNUSABLE);
    CHECK(test, path_seen);
}

static void t_a_slash_at_the_end_of_the_directory_is_dropped(ctest_t *test) {
    CHECK(test, vault_ready("KEYS_DIR=/srv/hostsim-keys//\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=zzpage\n"));
    usual_open = fix_sim.world.open;
    fix_sim.world.open = no_key_directory;
    path_seen = false;
    check_off(test, "cannot use the directory of KEYS_DIR");
    CHECK(test, path_seen);
}

static void t_a_page_without_its_files_stops_nobody(ctest_t *test) {
    root_key_page whole = vault_plan;
    CHECK(test, vault_ready(vault_lines));
    vault_plan.style.len = 0;
    check_off(test, "hostsim: no key page: its driver did not start");
    vault_plan = whole;
}

static void t_a_program_that_does_not_take_the_events_has_no_page(ctest_t *test) {
    root_key_page whole = vault_plan;
    CHECK(test, vault_ready(vault_lines));
    vault_plan.events.page_kind = VAULT_PAGE + 1;
    check_off(test, "hostsim: no key page: the program does not take its events");
    vault_plan = whole;
}

CTEST_SUITE("hostsim_keylines",
            {"a_missing_or_bad_line_is_named_and_the_server_runs_on", t_a_missing_or_bad_line_is_named_and_the_server_runs_on},
            {"without_the_lines_nothing_changes", t_without_the_lines_nothing_changes},
            {"two_equal_bots_in_the_file_silence_only_the_staff_bot", t_two_equal_bots_in_the_file_silence_only_the_staff_bot},
            {"a_program_without_a_page_ignores_the_lines", t_a_program_without_a_page_ignores_the_lines},
            {"a_taken_port_stops_nobody", t_a_taken_port_stops_nobody},
            {"a_directory_that_does_not_open_stops_nobody", t_a_directory_that_does_not_open_stops_nobody},
            {"a_slash_at_the_end_of_the_directory_is_dropped", t_a_slash_at_the_end_of_the_directory_is_dropped},
            {"a_page_without_its_files_stops_nobody", t_a_page_without_its_files_stops_nobody},
            {"a_program_that_does_not_take_the_events_has_no_page", t_a_program_that_does_not_take_the_events_has_no_page})
