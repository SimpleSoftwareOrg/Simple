#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

enum { OLDER = 1000, NEWEST = 1234 };

static char room[RUN_TOOLS_TEXT_BYTES];
static core_buf_t text;
static run_view screen;
static run_ledger_book book;

static bool says(const char *expected) {
    (void)core_buf_init(&text, room, sizeof room);
    run_tools_say_log(&text, &screen, &book);
    return !core_buf_overflow(&text) && core_str_eq(core_buf_str(&text), core_str_from_cstr(expected));
}

static void t_an_open_page_of_an_older_run_is_named_and_not_shown(ctest_t *test) {
    memset(&screen, 0, sizeof screen);
    screen.run_id = NEWEST;
    screen.log_count = 1;
    screen.total = 1;
    screen.text_bytes = 4;
    memcpy(screen.text, "one\n", 4);
    screen.patch.run_id = OLDER;
    screen.patch.what = RUN_SHOW_LOG;
    screen.patch.open = 1;
    book = (run_ledger_book){.used = 1};
    book.rows[0] = (run_ledger_row){.run_id = NEWEST, .phase = RUN_PHASE_RUNNING};
    CHECK(test, says("run 1234: running\nNot followed while the log of run 1000 is open"));
    screen.patch.run_id = NEWEST;
    CHECK(test, says("run 1234: running\nlines 1 to 1 of 1:\none"));
    screen.patch.run_id = OLDER;
    screen.patch.open = 0;
    CHECK(test, says("run 1234: running\nlines 1 to 1 of 1:\none"));
}

CTEST_SUITE("run_tools_log",
            {"an_open_page_of_an_older_run_is_named_and_not_shown", t_an_open_page_of_an_older_run_is_named_and_not_shown})
