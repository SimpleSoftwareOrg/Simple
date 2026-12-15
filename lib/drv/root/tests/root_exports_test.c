#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"
#include "lib/drv/root/tests/fixture.h"

enum { DESK = 1, ROWS = 2, ASK_AT_TURN = 2, TURNS = 40, STREAM = 5 };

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
    fx_on_turn = ask_once;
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
            {"a_program_without_rows_opens_no_export_directory", t_a_program_without_rows_opens_no_export_directory},
            {"rows_without_a_source_do_not_start", t_rows_without_a_source_do_not_start})
