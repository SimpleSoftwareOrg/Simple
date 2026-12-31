#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"

enum { DESK = 1, ROWS = 2, FIRST_STREAM = 5, SECOND_STREAM = 6, SOME_TURNS = 20 };

static const uint64_t MUCH_ROOM = (uint64_t)1 << 40;
static const ev_system *systems[2];
static ev_application application;
static root_binding rows[FX_BINDINGS + ROWS];
static ports_kfs_ops_t operations;
static bool removes;

static ports_kfs_err_t much_is_free(void *context, uint64_t *free_bytes) {
    (void)context;
    *free_bytes = MUCH_ROOM;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t remove_when_it_may(void *context, core_str_t name) {
    const ports_kfs_t files = simfs_port(&desk_files);
    (void)context;
    return removes ? files.ops->remove(files.ctx, name) : PORTS_KFS_E_IO;
}

static uint8_t make(const void *context, const exports_ask *ask, exports_text *text) {
    const exports_source source = desk_source();
    return context == NULL ? source.ops->make(source.context, ask, text) : EXPORT_NO_CASE;
}

static const exports_source_ops swap_source_ops = {.make = make};

static void prepare(void) {
    root_fx_reset();
    desk_reset();
    removes = true;
    systems[0] = fx_application.systems[0];
    systems[DESK] = desk_application.systems[0];
    application = (ev_application){.name = "swapexports", .systems = systems, .system_count = 2};
    fx_serving = &application;
    fx_export_files = simfs_port(&desk_files);
    operations = *fx_export_files.ops;
    operations.free_bytes = much_is_free;
    operations.remove = remove_when_it_may;
    fx_export_files.ops = &operations;
    memcpy(rows, fx_bindings, sizeof fx_bindings);
    rows[fx_config.binding_count++] = (root_binding){.system = DESK, .kind = KIND_WRITE, .driver = ROOT_DRIVER_EXPORTS};
    rows[fx_config.binding_count++] = (root_binding){.system = DESK, .kind = KIND_DROP, .driver = ROOT_DRIVER_EXPORTS};
    fx_config.bindings = rows;
    fx_config.exports = (exports_source){.ops = &swap_source_ops};
}

static bool asked(desk_ask ask) {
    evhost *host = &rootswap_one.running.memory->host;
    const evhost_input input = {.system = DESK, .kind = KIND_ASK, .len = sizeof ask, .payload = &ask};
    ask.starts = evhost_starts(host);
    return evhost_push(host, &input) == EVHOST_OK;
}

static desk_state book_now(void) {
    const evhost *host = &rootswap_one.running.memory->host;
    uint32_t bytes = 0;
    const void *state = evhost_state(host, DESK, evhost_selector(host, DESK, "clerk.book"), &bytes);
    desk_state book = {.waiting = UINT64_MAX};
    if (state != NULL && bytes == sizeof book) memcpy(&book, state, sizeof book);
    return book;
}

static bool exchanged(void) {
    swap_kit.offered = true;
    return swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1;
}

static bool expired_with_its_file(void) {
    const desk_state book = book_now();
    return book.written == 1 && book.last.stream == FIRST_STREAM && book.unknown == 0 && book.expired == 1 && desk_count().files == 0;
}

static void t_an_export_under_way_is_answered_before_the_exchange(ctest_t *test) {
    prepare();
    CHECK(test, swap_kit_starts() && asked((desk_ask){.stream = FIRST_STREAM, .case_id = DESK_CASE}));
    CHECK(test, exchanged());
    CHECK(test, expired_with_its_file());
    CHECK(test, asked((desk_ask){.stream = SECOND_STREAM, .case_id = DESK_CASE}));
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, book_now().written == 2 && desk_count().files == 1);
}

static void t_a_file_that_is_still_to_be_removed_goes_with_the_exchange(ctest_t *test) {
    desk_ask erase = {.erase = 1};
    prepare();
    CHECK(test, swap_kit_starts() && asked((desk_ask){.stream = FIRST_STREAM, .case_id = DESK_CASE}));
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    memcpy(erase.hash, book_now().last.hash, sizeof erase.hash);
    removes = false;
    CHECK(test, asked(erase));
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK_EQ_U64(test, exports_owed(&rootswap_one.running.memory->media.maker), 1);
    removes = true;
    CHECK(test, exchanged());
    CHECK(test, desk_count().files == 0 && exports_owed(&rootswap_one.running.memory->media.maker) == 0);
}

CTEST_SUITE("rootswap_exports",
            {"an_export_under_way_is_answered_before_the_exchange", t_an_export_under_way_is_answered_before_the_exchange},
            {"a_file_that_is_still_to_be_removed_goes_with_the_exchange", t_a_file_that_is_still_to_be_removed_goes_with_the_exchange})
