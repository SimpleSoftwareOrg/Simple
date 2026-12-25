#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

enum { ID_BYTES = 160, FILE_BYTES = 512 };

static const char base[] = "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n";
static const char reader_line[] = "ACCESS_READER_CLIENT_ID=demo-reader\n";
static const char desk_unset[] = "demo: ACCESS_DESK_CLIENT_ID is not set, so this worker does not exist";
static const char inbox_unset[] = "demo: ACCESS_INBOX_CLIENT_ID is not set, so this worker does not exist";
static const char desk_malformed[] = "demo: ACCESS_DESK_CLIENT_ID must be given once, with 1 to 128 printable ASCII "
                                     "characters, so this worker does not exist";
static const char inbox_malformed[] = "demo: ACCESS_INBOX_CLIENT_ID must be given once, with 1 to 128 printable ASCII "
                                      "characters, so this worker does not exist";
static char seen_reader[ID_BYTES];
static char seen_desk[ID_BYTES];
static char seen_inbox[ID_BYTES];
static char file[FILE_BYTES];
static bool seen;

static void keep_id(char *into, core_str_t text) {
    memset(into, 0, ID_BYTES);
    if (text.ptr != NULL && text.len < ID_BYTES) memcpy(into, text.ptr, text.len);
}

static void keep_ids(uint32_t turn) {
    (void)turn;
    if (seen || !fx_memory.listening) return;
    seen = true;
    keep_id(seen_reader, fx_memory.access.edge.reader_client_id);
    keep_id(seen_desk, fx_memory.access.edge.desk_client_id);
    keep_id(seen_inbox, fx_memory.access.edge.inbox_client_id);
}

static bool serves(const char *more) {
    root_fx_reset();
    fx_config.service_workers = true;
    seen = false;
    fx_on_turn = keep_ids;
    file[0] = '\0';
    if (sizeof base + sizeof reader_line + strlen(more) > sizeof file) return false;
    strcat(strcat(strcat(file, base), reader_line), more);
    return fx_write_credentials(file) && fx_serve(2) == ROOT_EXIT_OK && seen && strcmp(seen_reader, "demo-reader") == 0;
}

static bool workers_are(const char *desk, const char *inbox) {
    return strcmp(seen_desk, desk) == 0 && strcmp(seen_inbox, inbox) == 0;
}

static uint32_t worker_lines(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < fx_line_count(); index++) {
        if (strstr(fx_line_at(index)->text, "so this worker does not exist") != NULL) count++;
    }
    return count;
}

static void t_two_sound_settings_make_two_workers(ctest_t *test) {
    CHECK(test, serves("ACCESS_DESK_CLIENT_ID=demo-desk\nACCESS_INBOX_CLIENT_ID=demo-inbox\n"));
    CHECK(test, workers_are("demo-desk", "demo-inbox"));
    CHECK_EQ_U64(test, worker_lines(), 0);
}

static void t_a_missing_setting_is_one_plain_line(ctest_t *test) {
    CHECK(test, serves(""));
    CHECK(test, workers_are("", ""));
    CHECK(test, fx_said(desk_unset) && fx_said(inbox_unset));
    CHECK(test, !fx_said_error(desk_unset) && !fx_said_error(inbox_unset));
    CHECK_EQ_U64(test, worker_lines(), 2);
    CHECK(test, serves("ACCESS_INBOX_CLIENT_ID=demo-inbox\n"));
    CHECK(test, workers_are("", "demo-inbox") && fx_said(desk_unset));
    CHECK_EQ_U64(test, worker_lines(), 1);
}

static void t_a_faulty_setting_costs_only_its_own_worker(ctest_t *test) {
    static const char *const faulty[] = {"ACCESS_DESK_CLIENT_ID=\n", "ACCESS_DESK_CLIENT_ID\n",
                                         "ACCESS_DESK_CLIENT_ID=demo desk\n", "ACCESS_DESK_CLIENT_ID=demo-desk\r\n",
                                         "ACCESS_DESK_CLIENT_ID=a\nACCESS_DESK_CLIENT_ID=b\n",
                                         "ACCESS_DESK_CLIENT_ID=a\nACCESS_DESK_CLIENT_ID=a\n"};
    static char more[ID_BYTES];
    for (size_t index = 0; index < sizeof faulty / sizeof faulty[0]; index++) {
        more[0] = '\0';
        strcat(strcat(more, faulty[index]), "ACCESS_INBOX_CLIENT_ID=demo-inbox\n");
        CHECK(test, serves(more));
        CHECK(test, workers_are("", "demo-inbox"));
        CHECK(test, fx_said_error(desk_malformed));
        CHECK_EQ_U64(test, worker_lines(), 1);
    }
    CHECK(test, serves("ACCESS_DESK_CLIENT_ID=demo-desk\nACCESS_INBOX_CLIENT_ID=demo inbox\n"));
    CHECK(test, workers_are("demo-desk", "") && fx_said_error(inbox_malformed));
}

static void t_a_name_of_128_bytes_is_kept_and_129_is_not(ctest_t *test) {
    static char more[256];
    static char name[ID_BYTES];
    memset(more, 0, sizeof more);
    memset(name, 0, sizeof name);
    memset(name, 'a', 128);
    strcat(strcat(strcat(more, "ACCESS_DESK_CLIENT_ID="), name), "\n");
    CHECK(test, serves(more));
    CHECK(test, workers_are(name, ""));
    more[150] = 'a';
    more[151] = '\n';
    CHECK(test, serves(more));
    CHECK(test, workers_are("", "") && fx_said_error(desk_malformed));
}

static void t_two_equal_settings_leave_neither_worker(ctest_t *test) {
    CHECK(test, serves("ACCESS_DESK_CLIENT_ID=demo-both\nACCESS_INBOX_CLIENT_ID=demo-both\n"));
    CHECK(test, workers_are("", ""));
    CHECK(test, fx_said_error("demo: ACCESS_DESK_CLIENT_ID equals the setting of the other worker, "
                              "so this worker does not exist"));
    CHECK(test, fx_said_error("demo: ACCESS_INBOX_CLIENT_ID equals the setting of the other worker, "
                              "so this worker does not exist"));
    CHECK_EQ_U64(test, worker_lines(), 2);
}

static void t_the_readers_own_name_stays_the_readers(ctest_t *test) {
    CHECK(test, serves("ACCESS_DESK_CLIENT_ID=demo-reader\nACCESS_INBOX_CLIENT_ID=demo-inbox\n"));
    CHECK(test, workers_are("", "demo-inbox"));
    CHECK(test, fx_said_error("demo: ACCESS_DESK_CLIENT_ID equals ACCESS_READER_CLIENT_ID, "
                              "so this worker does not exist"));
    CHECK_EQ_U64(test, worker_lines(), 1);
}

static void t_no_line_shows_a_value(ctest_t *test) {
    CHECK(test, serves("ACCESS_DESK_CLIENT_ID=demo-both\nACCESS_INBOX_CLIENT_ID=demo-both\n"));
    for (uint32_t index = 0; index < fx_line_count(); index++) {
        CHECK(test, strstr(fx_line_at(index)->text, "demo-both") == NULL);
    }
}

static void t_an_application_that_wants_no_workers_has_none(ctest_t *test) {
    root_fx_reset();
    seen = false;
    fx_on_turn = keep_ids;
    CHECK(test, fx_write_credentials("ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n"
                                     "ACCESS_DESK_CLIENT_ID=demo-desk\n"));
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    CHECK(test, seen && workers_are("", ""));
    CHECK_EQ_U64(test, worker_lines(), 0);
}

CTEST_SUITE("root_workers", {"two_sound_settings_make_two_workers", t_two_sound_settings_make_two_workers},
            {"a_missing_setting_is_one_plain_line", t_a_missing_setting_is_one_plain_line},
            {"a_faulty_setting_costs_only_its_own_worker", t_a_faulty_setting_costs_only_its_own_worker},
            {"a_name_of_128_bytes_is_kept_and_129_is_not", t_a_name_of_128_bytes_is_kept_and_129_is_not},
            {"two_equal_settings_leave_neither_worker", t_two_equal_settings_leave_neither_worker},
            {"the_readers_own_name_stays_the_readers", t_the_readers_own_name_stays_the_readers},
            {"no_line_shows_a_value", t_no_line_shows_a_value},
            {"an_application_that_wants_no_workers_has_none", t_an_application_that_wants_no_workers_has_none})
