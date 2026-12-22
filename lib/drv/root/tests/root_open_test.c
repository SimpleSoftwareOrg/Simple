#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

static const unsigned char TORN[] = {0x52, 0x41, 0x57, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};

static void t_a_poisoned_file_is_a_start_failure(ctest_t *test) {
    root_fx_reset();
    CHECK(test, fx_data_put("events.raw.poisoned", "1024\n"));
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the event file is poisoned; reboot or verify it, then run demo unpoison"));
    CHECK(test, !fx_said("serving"));
    CHECK(test, !fx_lock_held);
    CHECK_EQ_U64(test, fx_lock_releases, 1);
    CHECK(test, fx_store_zero());
}

static void t_a_held_lock_says_another_server_runs(ctest_t *test) {
    root_fx_reset();
    fx_lock_busy = true;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line_at(0)->text, "demo: another server is already running on /srv/demo/events.raw.lock");
    CHECK(test, !fx_data_has("events.raw"));
    CHECK_EQ_U64(test, fx_lock_releases, 0);
    CHECK(test, fx_store_zero());
}

static void t_the_lock_is_taken_before_the_blob_directory_opens(ctest_t *test) {
    root_fx_reset();
    fx_refused_place = ROOT_PLACE_BLOBS;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot open the blob directory: /srv/demo/blobs"));
    CHECK_EQ_U64(test, fx_lock_acquires, 1);
    CHECK_EQ_U64(test, fx_lock_releases, 1);
    CHECK(test, !fx_lock_held);
    CHECK(test, !fx_data_has("events.raw"));
}

static void t_an_unopened_data_directory_is_named(ctest_t *test) {
    root_fx_reset();
    fx_refused_place = ROOT_PLACE_DATA;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot open the data directory: /srv/demo"));
    CHECK_EQ_U64(test, fx_lock_acquires, 0);
}

static bool said(const char *text) {
    for (uint32_t index = 0; index < fx_line_count(); index++) {
        if (strstr(fx_line_at(index)->text, text) != NULL) return true;
    }
    return false;
}

static void t_an_older_build_says_what_a_newer_one_left(ctest_t *test) {
    root_fx_reset();
    fx_serving = fx_newer_application();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    fx_serving = &fx_application;
    fx_lines_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.report.future_systems, 1);
    CHECK_EQ_U64(test, fx_memory.report.ahead_catalogs, 0);
    CHECK_EQ_U64(test, fx_memory.report.skipped, 4);
    CHECK(test, said("demo: newer build: 1 systems, 0 catalogs ahead, 4 records skipped"));
    fx_lines_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK(test, said("demo: newer build: 1 systems, 0 catalogs ahead, 4 records skipped"));
    fx_serving = fx_newer_application();
    fx_lines_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.report.skipped, 0);
    CHECK(test, !said("newer build:"));
}

static void t_a_torn_end_is_cut_saved_and_said(ctest_t *test) {
    char expected[160];
    uint64_t whole;
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    whole = fx_data_size("events.raw");
    CHECK(test, whole > 0);
    CHECK(test, fx_data_append("events.raw", TORN, sizeof TORN));
    fx_lines_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.report.torn_bytes, sizeof TORN);
    CHECK(test, fx_memory.report.saved);
    CHECK_EQ_U64(test, fx_memory.report.saved_at, 0);
    CHECK(test, fx_data_has("events.raw.cut"));
    CHECK(test, fx_said_error("demo: cut 11 bytes from the end of events.raw at offset "));
    CHECK(test, snprintf(expected, sizeof expected, "demo: cut 11 bytes from the end of events.raw at offset %llu; %s",
                         (unsigned long long)whole, "saved in events.raw.cut at 0") > 0);
    CHECK_EQ_STR(test, fx_line_at(0)->text, expected);
    CHECK(test, fx_said("torn bytes cut 11"));
}

static void t_an_unsaved_torn_end_does_not_start(ctest_t *test) {
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK(test, fx_data_append("events.raw", TORN, sizeof TORN));
    fx_lines_reset();
    fx_data_room(4);
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot save the torn end of events.raw to events.raw.cut"));
    CHECK(test, !fx_said("serving"));
    CHECK(test, fx_store_zero());
}

static void serve_a_build_with_larger_steps(void) {
    static ev_system larger;
    static const ev_system *const systems[] = {&larger};
    static ev_application application;
    static evhost_config host;
    larger = *fx_application.systems[0];
    larger.step_bytes = 2u * FX_STEP_BYTES;
    application = fx_application;
    application.systems = systems;
    host = fx_template();
    host.application = &application;
    host.group_bytes = larger.step_bytes;
    fx_config.host = &host;
}

static void t_a_refused_file_whose_torn_end_was_cut_says_so(ctest_t *test) {
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK(test, fx_data_append("events.raw", TORN, sizeof TORN));
    serve_a_build_with_larger_steps();
    fx_lines_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot open the event file: it was made for another group size than this build can use"));
    CHECK(test, fx_data_has("events.raw.cut"));
    CHECK(test, fx_said_error("demo: cut 11 bytes from the end of events.raw at offset "));
    CHECK(test, !said("nothing was changed"));
}

CTEST_SUITE("root_open",
            {"a_refused_file_whose_torn_end_was_cut_says_so", t_a_refused_file_whose_torn_end_was_cut_says_so},
            {"an_older_build_says_what_a_newer_one_left", t_an_older_build_says_what_a_newer_one_left},
            {"a_poisoned_file_is_a_start_failure", t_a_poisoned_file_is_a_start_failure},
            {"a_held_lock_says_another_server_runs", t_a_held_lock_says_another_server_runs},
            {"the_lock_is_taken_before_the_blob_directory_opens", t_the_lock_is_taken_before_the_blob_directory_opens},
            {"an_unopened_data_directory_is_named", t_an_unopened_data_directory_is_named},
            {"a_torn_end_is_cut_saved_and_said", t_a_torn_end_is_cut_saved_and_said},
            {"an_unsaved_torn_end_does_not_start", t_an_unsaved_torn_end_does_not_start})
