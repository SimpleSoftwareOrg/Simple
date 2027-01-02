#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/drv/keystore/tests/made_store.h"
#include "systems/posting/system/posting_system.h"

enum { TEXT_BYTES = 1024, LOOKS_MS = 60000, BAD_SETS = 7, STRAY_SETS = 4, SETTLED_MS = 12000 };

static const char SOCKET[] = "KEYSTORE_SOCKET=/made/up/store.sock\n";
static const char ROLE[] = "KEYSTORE_ROLE=";
static const char SECRET[] = "KEYSTORE_SECRET=";
static const char REFUSED[] = "clubd: cannot start: the key store is not set up: the credentials file needs KEYSTORE_SOCKET, ";

static const char ALL_WITH_HOSTS[] = "KEYSTORE_SOCKET=/zzfake/store.sock\nKEYSTORE_ROLE=zzfake\nKEYSTORE_SECRET=zzfake\n"
                                     "KEYSTORE_SOCKET_HOSTS=zzfake.example\nKEYSTORE_ROLE_HOSTS=zzfake.example\n"
                                     "KEYSTORE_SECRET_HOSTS=zzfake.example\n";

static const char *const BAD_LINES[BAD_SETS] = {
    "KEYSTORE_SOCKET=/zzfake/store.sock\n",
    "KEYSTORE_ROLE=zzfake\n",
    "KEYSTORE_SECRET=zzfake\n",
    "KEYSTORE_SOCKET=zzfake/store.sock\nKEYSTORE_ROLE=zzfake\nKEYSTORE_SECRET=zzfake\n",
    "KEYSTORE_SOCKET=/zzfake/store.sock\nKEYSTORE_ROLE=zzfake zzfake\nKEYSTORE_SECRET=zzfake\n",
    "KEYSTORE_SOCKET=/zzfake/store.sock\nKEYSTORE_ROLE=zzfake\nKEYSTORE_SECRET=zzfake_zzfake\n",
    ALL_WITH_HOSTS};

static const char *const STRAY_LINES[STRAY_SETS][2] = {
    {"KEYSTORE_ADDRESS=/zzfake/store.sock\n", "that begins like those of the key store and is none of them: KEYSTORE_ADDRESS"},
    {"KEYSTORE_ROLE_ID=zzfake\n", "that begins like those of the key store and is none of them: KEYSTORE_ROLE_ID"},
    {"KEYSTORE_SECRET_ID=zzfake\nKEYSTORE_SECRET_ID_HOSTS=zzfake.example\n",
     "that begins like those of the key store and is none of them: KEYSTORE_SECRET_ID"},
    {"KEYSTORE_SOCKET=/zzfake/store.sock\nKEYSTORE_ROLE=zzfake\nKEYSTORE_SECRET=zzfake\nKEYSTORE_=zzfake\n",
     "that begins like those of the key store and is none of them: KEYSTORE_"}};

static made_store made;
static char text_bytes[TEXT_BYTES];

static void put(core_buf_t *text, const char *part) { core_buf_put_str(text, core_str_from_cstr(part)); }

static const char *credentials_with(const char *lines) {
    core_buf_t text;
    (void)core_buf_init(&text, text_bytes, sizeof text_bytes);
    put(&text, "ACCESS_ISSUER=");
    core_buf_put_str(&text, hostsim_setting("issuer"));
    put(&text, "\nACCESS_AUDIENCE=");
    core_buf_put_str(&text, hostsim_setting("audience"));
    put(&text, "\nACCESS_READER_CLIENT_ID=");
    core_buf_put_str(&text, hostsim_setting("reader_client_id"));
    put(&text, "\nACCESS_MODE=enforce\n");
    put(&text, lines);
    return core_buf_overflow(&text) ? NULL : text_bytes;
}

static const char *store_lines(void) {
    static char lines[TEXT_BYTES];
    core_buf_t text;
    (void)core_buf_init(&text, lines, sizeof lines);
    put(&text, SOCKET);
    put(&text, ROLE);
    put(&text, made_role);
    put(&text, "\n");
    put(&text, SECRET);
    put(&text, made_secret);
    put(&text, "\n");
    return lines;
}

static bool prepared(const char *lines) {
    if (!kit_ready(credentials_with(lines))) return false;
    made_store_init(&made, &clubd_kit_sim.clock);
    clubd_kit_sim.world.local = &made_sys;
    clubd_kit_sim.world.local_context = &made;
    return hostsim_serve_keys(&clubd_kit_sim) == 1;
}

static bool serving(const char *lines) {
    return prepared(lines) && hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet();
}

static bool memory_holds(const char *text) {
    const unsigned char *bytes = (const unsigned char *)&clubd_kit_sim.memory;
    const size_t len = strlen(text);
    ctest_raw(bytes, sizeof clubd_kit_sim.memory);
    for (size_t offset = 0; offset + len <= sizeof clubd_kit_sim.memory; offset++) {
        if (bytes[offset] == (unsigned char)text[0] && memcmp(bytes + offset, text, len) == 0) return true;
    }
    return false;
}

static uint8_t store_in_the_log(void) {
    posting_key_look look;
    return posting_key_look_of(&posting_system, 1u, &look) ? look.store : UINT8_MAX;
}

static void t_what_the_store_is_goes_into_the_log(ctest_t *test) {
    uint64_t dropped;
    CHECK(test, serving(store_lines()));
    dropped = clubd_kit_sim.memory.dropped;
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, LOOKS_MS), HOSTSIM_RUNNING);
    CHECK(test, made.asked[MADE_SEAL] > 1);
    CHECK_EQ_I64(test, keystore_state_of(&clubd_kit_sim.memory.vault.store), KEYSTORE_IS_OPEN);
    CHECK(test, clubd_kit_sim.memory.calls.config.keystore == &clubd_kit_sim.memory.vault.store);
    CHECK_EQ_U64(test, store_in_the_log(), POSTING_KEY_STORE_OPEN);
    made.sealed = true;
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, LOOKS_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, store_in_the_log(), POSTING_KEY_STORE_LOCKED);
    made.sealed = false;
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, LOOKS_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, store_in_the_log(), POSTING_KEY_STORE_OPEN);
    CHECK_EQ_U64(test, clubd_kit_sim.memory.dropped, dropped);
    CHECK_EQ_I64(test, hostsim_stop(&clubd_kit_sim), ROOT_EXIT_OK);
}

static void t_without_the_lines_there_is_no_store(ctest_t *test) {
    CHECK(test, serving(""));
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, LOOKS_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, made.asked[MADE_SEAL] + made.asked[MADE_LOGIN], 0);
    CHECK(test, clubd_kit_sim.memory.calls.config.keystore == NULL);
    CHECK_EQ_U64(test, clubd_kit_sim.memory.vault.table_count, 0);
    CHECK_EQ_I64(test, hostsim_stop(&clubd_kit_sim), ROOT_EXIT_OK);
}

static void t_lines_that_do_not_fit_stop_the_start(ctest_t *test) {
    for (uint32_t row = 0; row < BAD_SETS; row++) {
        CHECK(test, prepared(BAD_LINES[row]));
        CHECK_EQ_I64(test, hostsim_start(&clubd_kit_sim), ROOT_EXIT_FAILED);
        CHECK_EQ_U64(test, kit_said(REFUSED), 1);
        CHECK_EQ_U64(test, kit_said("zzfake"), 0);
        CHECK(test, !kit_data_has("events.raw"));
    }
}

static void t_a_line_that_only_looks_like_one_stops_the_start(ctest_t *test) {
    for (uint32_t row = 0; row < STRAY_SETS; row++) {
        CHECK(test, prepared(STRAY_LINES[row][0]));
        CHECK_EQ_I64(test, hostsim_start(&clubd_kit_sim), ROOT_EXIT_FAILED);
        CHECK_EQ_U64(test, kit_said(STRAY_LINES[row][1]), 1);
        CHECK_EQ_U64(test, kit_said("zzfake"), 0);
        CHECK(test, !kit_data_has("events.raw"));
    }
}

static bool wiped(void) {
    return !memory_holds(made_role) && !memory_holds(made_secret) && !memory_holds(made_token) && made.open == 0;
}

static void t_every_way_out_wipes_the_store(ctest_t *test) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_FSYNC_IO, .arg = 1};
    CHECK(test, serving(store_lines()));
    CHECK(test, memory_holds(made_role));
    made.slow_ms = SETTLED_MS;
    clubd_kit_sim.memory.vault.store.token[0] = made_token[0];
    CHECK_EQ_I64(test, hostsim_stop(&clubd_kit_sim), ROOT_EXIT_OK);
    CHECK(test, wiped());
    CHECK_EQ_U64(test, clubd_kit_sim.memory.vault.store.token[0], 0);
    CHECK(test, serving(store_lines()));
    clubd_kit_sim.memory.vault.store.token[0] = made_token[0];
    CHECK(test, club_disk_fault(&fault));
    (void)clubd_kit_tool(hostsim_now(&clubd_kit_sim), "people", "\"action\":\"list\"");
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, SETTLED_MS), ROOT_EXIT_HOST);
    CHECK(test, wiped());
    CHECK_EQ_U64(test, clubd_kit_sim.memory.vault.store.token[0], 0);
}

CTEST_SUITE("clubd_key_store",
            {"what_the_store_is_goes_into_the_log", t_what_the_store_is_goes_into_the_log},
            {"without_the_lines_there_is_no_store", t_without_the_lines_there_is_no_store},
            {"lines_that_do_not_fit_stop_the_start", t_lines_that_do_not_fit_stop_the_start},
            {"a_line_that_only_looks_like_one_stops_the_start", t_a_line_that_only_looks_like_one_stops_the_start},
            {"every_way_out_wipes_the_store", t_every_way_out_wipes_the_store})
