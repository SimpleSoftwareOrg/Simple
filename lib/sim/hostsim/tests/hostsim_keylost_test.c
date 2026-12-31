#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/vault.h"

enum { KEYLOST_TEXT_BYTES = 1024, KEYLOST_RUN_MS = 500 };

typedef enum keylost_fault { KEYLOST_NONE = 0, KEYLOST_DAMAGED, KEYLOST_GONE, KEYLOST_DIRECTORY } keylost_fault;

typedef struct keylost_case {
    keylost_fault fault;
    const char *lines;
    const char *said;
} keylost_case;

static const char KEYLOST_FILE_KEY[] = "ALPHA_KEY=zz-invented-old-value-0001\nALPHA_KEY_HOSTS=api.alpha.example\n";
static const char KEYLOST_OLD[] = "zz-invented-old-value-0001";
static const char KEYLOST_NEW[] = "zz-invented-new-value-0002";
static const char KEYLOST_LINES[] = "KEYS_DIR=/srv/hostsim-keys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\n"
                                    "KEYS_AUDIENCE=0b8c7d6e5f4a39281706f5e4d3c2b1a0\n";
static const char KEYLOST_NO_DIR[] = "KEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=0b8c7d6e5f4a39281706f5e4d3c2b1a0\n";

static const keylost_case KEYLOST_CASES[] = {
    {KEYLOST_DAMAGED, KEYLOST_LINES, "hostsim: the key book is damaged"},
    {KEYLOST_GONE, KEYLOST_LINES, "hostsim: there is no key book in KEYS_DIR"},
    {KEYLOST_DIRECTORY, KEYLOST_LINES, "hostsim: no key page: cannot use the directory of KEYS_DIR"},
    {KEYLOST_NONE, KEYLOST_NO_DIR, "hostsim: no key page: the credentials file lacks KEYS_DIR"},
    {KEYLOST_NONE, "KEYS_DIR=relative\n", "hostsim: no key page: the credentials file lacks KEYS_PORT"},
    {KEYLOST_NONE, "KEYS_AUDIENCE=0b8c7d6e5f4a39281706f5e4d3c2b1a0\n", "hostsim: no key page: the credentials file lacks KEYS_DIR"},
};

static char keylost_text[KEYLOST_TEXT_BYTES];
static bool (*keylost_open)(void *context, uint8_t place, const char *path, ports_kfs_t *files);

static bool keylost_refuses(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    return place != ROOT_PLACE_KEYS && keylost_open(context, place, path, files);
}

static const char *with_old_key(const char *lines) {
    int wrote = snprintf(keylost_text, sizeof keylost_text, "%s%s", lines, KEYLOST_FILE_KEY);
    return wrote > 0 && (size_t)wrote < sizeof keylost_text ? keylost_text : "";
}

static bool in_use(const char *value) {
    core_str_t found = secrets_for_host(&fix_sim.memory.store, core_str_from_cstr("ALPHA_KEY"), core_str_from_cstr("api.alpha.example"));
    return core_str_eq(found, core_str_from_cstr(value));
}

static bool faulted(keylost_fault fault) {
    if (fault == KEYLOST_DAMAGED) return vault_put("keys.book", "zzdamaged");
    if (fault == KEYLOST_GONE) return vault_drop("keys.book");
    if (fault == KEYLOST_DIRECTORY) fix_sim.world.open = keylost_refuses;
    return true;
}

static bool changed(secrets_key_kind kind, const char *value) {
    secrets_change change = {.kind = kind, .number = 1, .value = core_str_from_cstr(value), .person = 7, .seconds = 1800000000};
    keybook_fact facts;
    return secrets_key_change(&fix_sim.memory.store, &change, &facts) == SECRETS_KEY_OK;
}

static bool removed_on_the_page(void) {
    if (!vault_ready(with_old_key(KEYLOST_LINES)) || !vault_started() || !in_use(KEYLOST_OLD)) return false;
    keylost_open = fix_sim.world.open;
    return changed(SECRETS_KEY_SET, KEYLOST_NEW) && changed(SECRETS_KEY_REMOVE, "") && vault_silent();
}

static bool credentials_are(const char *lines) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_SECRETS);
    static char text[KEYLOST_TEXT_BYTES];
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    int wrote = snprintf(text, sizeof text, "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\n%s", (int)issuer.len, issuer.ptr,
                         (int)audience.len, audience.ptr, with_old_key(lines));
    if (wrote <= 0 || (size_t)wrote >= sizeof text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){text, strlen(text)}, 0600) == PORTS_KFS_OK;
}

static bool again(const char *lines) {
    fix_sim.client_count = 0;
    return hostsim_stop(&fix_sim) == ROOT_EXIT_OK && credentials_are(lines) && vault_started();
}

static void check_lost(ctest_t *test, const keylost_case *lost) {
    uint32_t silent;
    CHECK(test, removed_on_the_page());
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    silent = hostsim_said(&fix_sim, "have no value now, also not from the credentials file");
    CHECK(test, faulted(lost->fault) && credentials_are(lost->lines) && vault_started());
    CHECK(test, vault_silent());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, lost->said), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "have no value now, also not from the credentials file"), silent + 1u);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "zz-invented"), 0);
    CHECK(test, vault_connector_answers());
}

static void t_a_removed_key_stays_out_of_use_without_a_usable_book(ctest_t *test) {
    for (size_t index = 0; index < sizeof KEYLOST_CASES / sizeof KEYLOST_CASES[0]; index++) check_lost(test, &KEYLOST_CASES[index]);
}

static void t_without_the_lines_the_credentials_file_is_used_alone(ctest_t *test) {
    CHECK(test, vault_ready(KEYLOST_FILE_KEY));
    CHECK(test, vault_drop("keys.new") && vault_started());
    CHECK(test, in_use(KEYLOST_OLD));
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "key"), 0);
    CHECK_EQ_U64(test, fix_sim.memory.store.keys.state, SECRETS_BOOK_CLOSED);
    CHECK(test, !vault_has("keys.book"));
}

static void t_taking_the_lines_out_goes_back_to_the_credentials_file(ctest_t *test) {
    CHECK(test, removed_on_the_page());
    CHECK(test, again(""));
    CHECK(test, in_use(KEYLOST_OLD));
}

static void t_an_empty_directory_gets_no_book_by_itself(ctest_t *test) {
    CHECK(test, vault_ready(with_old_key(KEYLOST_LINES)) && vault_drop("keys.new"));
    CHECK(test, vault_started() && vault_connector_answers());
    CHECK(test, vault_silent() && !vault_has("keys.book"));
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "create the empty file keys.new in KEYS_DIR for a new book; then restart"), 1);
    CHECK_EQ_U64(test, vault_get("GET /keys", "wrong_audience"), 200);
    CHECK_EQ_U64(test, vault_get("GET /keys/list", "wrong_audience"), 503);
    CHECK(test, !changed(SECRETS_KEY_SET, KEYLOST_NEW) && !vault_has("keys.book"));
}

static void t_the_file_for_a_new_book_works_once(ctest_t *test) {
    CHECK(test, vault_ready(with_old_key(KEYLOST_LINES)) && vault_has("keys.new"));
    CHECK(test, vault_started() && vault_connector_answers());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: a new key book was started"), 1);
    CHECK(test, vault_has("keys.book") && !vault_has("keys.new") && in_use(KEYLOST_OLD));
    CHECK_EQ_U64(test, vault_get("GET /keys/list", "wrong_audience"), 200);
}

static void t_a_new_book_that_is_lost_is_not_made_again(ctest_t *test) {
    CHECK(test, vault_ready(with_old_key(KEYLOST_LINES)) && vault_started());
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, vault_drop("keys.book") && vault_started() && vault_silent());
}

static void t_the_file_for_a_new_book_never_replaces_a_book(ctest_t *test) {
    CHECK(test, removed_on_the_page() && vault_put("keys.new", ""));
    CHECK(test, again(KEYLOST_LINES));
    CHECK(test, vault_silent() && !vault_has("keys.new"));
    CHECK_EQ_U64(test, fix_sim.memory.store.keys.book.count, 1);
}

static void t_the_file_for_a_new_book_does_not_replace_a_damaged_one(ctest_t *test) {
    CHECK(test, vault_ready(with_old_key(KEYLOST_LINES)));
    CHECK(test, vault_put("keys.book", "zzdamaged") && vault_started());
    CHECK(test, vault_silent() && !vault_has("keys.new"));
}

static void t_a_damaged_book_that_is_moved_away_starts_no_new_one(ctest_t *test) {
    CHECK(test, removed_on_the_page() && vault_put("keys.book", "zzdamaged") && vault_put("keys.new", ""));
    CHECK(test, again(KEYLOST_LINES) && vault_silent());
    CHECK(test, vault_drop("keys.book") && again(KEYLOST_LINES));
    CHECK(test, vault_silent() && !vault_has("keys.book"));
}

CTEST_SUITE("hostsim_keylost",
            {"a_removed_key_stays_out_of_use_without_a_usable_book", t_a_removed_key_stays_out_of_use_without_a_usable_book},
            {"without_the_lines_the_credentials_file_is_used_alone", t_without_the_lines_the_credentials_file_is_used_alone},
            {"taking_the_lines_out_goes_back_to_the_credentials_file", t_taking_the_lines_out_goes_back_to_the_credentials_file},
            {"an_empty_directory_gets_no_book_by_itself", t_an_empty_directory_gets_no_book_by_itself},
            {"the_file_for_a_new_book_works_once", t_the_file_for_a_new_book_works_once},
            {"a_new_book_that_is_lost_is_not_made_again", t_a_new_book_that_is_lost_is_not_made_again},
            {"the_file_for_a_new_book_does_not_replace_a_damaged_one", t_the_file_for_a_new_book_does_not_replace_a_damaged_one},
            {"a_damaged_book_that_is_moved_away_starts_no_new_one", t_a_damaged_book_that_is_moved_away_starts_no_new_one},
            {"the_file_for_a_new_book_never_replaces_a_book", t_the_file_for_a_new_book_never_replaces_a_book})
