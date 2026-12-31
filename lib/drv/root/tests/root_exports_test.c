#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"
#include "lib/drv/root/tests/fixture.h"

enum { DESK = 1, ROWS = 2, ASK_AT_TURN = 2, LATER_AT_TURN = 15, GOES_AT_TURN = 25, TURNS = 40, STREAM = 5, MINUTE_MS = 60000 };

static const ev_system *systems[2];
static ev_application application;
static root_binding rows[FX_BINDINGS + ROWS];
static bool pushed;

static void ask_once(uint32_t turn) {
    desk_ask ask = {.stream = STREAM, .case_id = DESK_CASE};
    evhost_input input = {.system = DESK, .kind = KIND_ASK, .len = sizeof ask, .payload = &ask};
    if (turn != ASK_AT_TURN) return;
    ask.starts = evhost_starts(&fx_memory.host);
    pushed = evhost_push(&fx_memory.host, &input) == EVHOST_OK;
}

static const fx_turn_ops ask_once_ops = {.on_turn = ask_once};

static void prepare(void) {
    root_fx_reset();
    desk_reset();
    systems[0] = fx_application.systems[0];
    systems[DESK] = desk_application.systems[0];
    application = (ev_application){.name = "rootexports", .systems = systems, .system_count = 2};
    fx_serving = &application;
    fx_export_files = simfs_port(&desk_files);
    memcpy(rows, fx_bindings, sizeof fx_bindings);
    rows[fx_config.binding_count++] = (root_binding){.system = DESK, .kind = KIND_WRITE, .driver = ROOT_DRIVER_EXPORTS};
    rows[fx_config.binding_count++] = (root_binding){.system = DESK, .kind = KIND_DROP, .driver = ROOT_DRIVER_EXPORTS};
    fx_config.bindings = rows;
    fx_config.exports = desk_source();
    fx_on_turn = &ask_once_ops;
    pushed = false;
}

static void check_answered(ctest_t *test, uint32_t made) {
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_OK);
    CHECK(test, pushed);
    CHECK_EQ_U64(test, desk.waiting, 0);
    CHECK_EQ_U64(test, desk.last.stream, STREAM);
    CHECK_EQ_U64(test, desk_made, made);
    CHECK(test, fx_said("serving http://127.0.0.1:8080"));
    CHECK(test, fx_front.book.ticks > 0);
    CHECK(test, fx_said("answered"));
}

static void check_disk(ctest_t *test) {
    fx_requests = 1;
    check_answered(test, 0);
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_DISK);
    CHECK(test, fx_said_error("demo: cannot use the export directory, so no case can be exported: /srv/demo/exports"));
}

static void t_a_directory_that_does_not_open_is_answered_with_disk(ctest_t *test) {
    prepare();
    fx_refused_place = ROOT_PLACE_EXPORTS;
    check_disk(test);
}

static void t_a_directory_that_cannot_be_read_is_answered_with_disk(ctest_t *test) {
    prepare();
    CHECK(test, desk_fault(SIMFS_FAULT_DIE, 1));
    CHECK(test, simfs_append_sync(&desk_files, core_str_from_cstr("last"), "x", 1) != PORTS_KFS_OK);
    check_disk(test);
}

static void t_the_disk_floor_is_kept(ctest_t *test) {
    prepare();
    fx_requests = 1;
    check_answered(test, 1);
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_NO_ROOM);
    CHECK(test, !fx_said("export directory"));
    CHECK_EQ_U64(test, desk_count().files, 0);
}

static ports_kfs_err_t remove_from_a_turn_on(void *context, core_str_t name) {
    ports_kfs_t files = simfs_port(&desk_files);
    (void)context;
    return fx_turns < GOES_AT_TURN ? PORTS_KFS_E_IO : files.ops->remove(files.ctx, name);
}

static void erase_two(uint32_t turn) {
    desk_ask ask = {.starts = evhost_starts(&fx_memory.host), .erase = 1};
    evhost_input input = {.system = DESK, .kind = KIND_ASK, .len = sizeof ask, .payload = &ask};
    if (turn == LATER_AT_TURN || turn == GOES_AT_TURN) simclock_advance(&fx_clock, MINUTE_MS);
    if (turn != ASK_AT_TURN) return;
    ask.hash[0] = 1;
    pushed = evhost_push(&fx_memory.host, &input) == EVHOST_OK;
    ask.hash[0] = 2;
    pushed = evhost_push(&fx_memory.host, &input) == EVHOST_OK && pushed;
}

static const fx_turn_ops erase_two_ops = {.on_turn = erase_two};

static void t_files_that_stay_are_told_once_and_once_when_they_are_gone(ctest_t *test) {
    static ports_kfs_ops_t operations;
    prepare();
    operations = *fx_export_files.ops;
    operations.remove = remove_from_a_turn_on;
    fx_export_files.ops = &operations;
    fx_on_turn = &erase_two_ops;
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_OK);
    CHECK(test, pushed);
    CHECK_EQ_U64(test, fx_said_count("demo: could not remove a file, trying again; files to remove: "), 1);
    CHECK_EQ_U64(test, fx_said_count("files to remove: 2"), 1);
    CHECK_EQ_U64(test, fx_said_count("demo: every file that was to be removed is gone"), 1);
    CHECK_EQ_U64(test, exports_owed(&fx_memory.media.maker), 0);
}

static void t_a_program_without_rows_opens_no_export_directory(ctest_t *test) {
    prepare();
    fx_serving = &fx_application;
    fx_config.binding_count -= ROWS;
    fx_on_turn = NULL;
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_opens, 3);
}

static void t_rows_without_a_source_do_not_start(ctest_t *test) {
    prepare();
    fx_config.exports.make = NULL;
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot start: the export driver did not initialise"));
}

CTEST_SUITE("root_exports",
            {"a_directory_that_does_not_open_is_answered_with_disk", t_a_directory_that_does_not_open_is_answered_with_disk},
            {"a_directory_that_cannot_be_read_is_answered_with_disk", t_a_directory_that_cannot_be_read_is_answered_with_disk},
            {"the_disk_floor_is_kept", t_the_disk_floor_is_kept},
            {"files_that_stay_are_told_once_and_once_when_they_are_gone", t_files_that_stay_are_told_once_and_once_when_they_are_gone},
            {"a_program_without_rows_opens_no_export_directory", t_a_program_without_rows_opens_no_export_directory},
            {"rows_without_a_source_do_not_start", t_rows_without_a_source_do_not_start})
