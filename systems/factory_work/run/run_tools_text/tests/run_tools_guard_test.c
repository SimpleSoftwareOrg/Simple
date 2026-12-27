#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

enum { GUARD_RUN = 1234 };

static char room[RUN_TOOLS_TEXT_BYTES];
static core_buf_t text;
static run_ledger_book book;
static run_view screen;
static run_ledger_row row = {.run_id = GUARD_RUN, .issue = 576, .patch_bytes = 5321, .files = 3, .patch = {1}, .phase = RUN_PHASE_READY,
                             .outcome = RUN_AGENT_SUCCESS};
static run_tools_row_view shown = {.row = &row, .book = &book};

static bool holds(const char *part) {
    return !core_buf_overflow(&text) && core_str_find(core_buf_str(&text), core_str_from_cstr(part)) != CORE_NPOS;
}

static bool says(const run_view *known, const char *want) {
    shown.screen = known;
    (void)core_buf_init(&text, room, sizeof room);
    run_tools_say_run(&text, &shown);
    return holds(want);
}

static run_screen_guard *fresh_guard(void) {
    memset(&screen, 0, sizeof screen);
    screen.guards[0].run_id = GUARD_RUN;
    return &screen.guards[0];
}

static void t_without_a_list_nothing_is_known(ctest_t *test) {
    static const char unknown[] = "\nprotected files: not known here, look at the names of the changed files";
    run_screen_guard *guard = fresh_guard();
    CHECK(test, says(NULL, unknown));
    guard->run_id = 0;
    CHECK(test, says(&screen, unknown));
    guard->run_id = GUARD_RUN + 1;
    CHECK(test, says(&screen, unknown));
}

static void t_none_is_said_only_of_what_was_compared(ctest_t *test) {
    run_screen_guard *guard = fresh_guard();
    CHECK(test, says(&screen, "\nprotected files: none") && !holds("none among") && !holds("not compared"));
    guard->unread_files = 2;
    CHECK(test, says(&screen, "\nprotected files: none among the names that were compared\nnot compared, look yourself: 2 files with long names"));
}

static void t_the_protected_files_are_named(ctest_t *test) {
    static const char rows[] = "owner tools/guard/files.tsv\nreaders tools/checks/gate.toml\n";
    run_screen_guard *guard = fresh_guard();
    guard->files = 3;
    guard->bytes = sizeof rows - 1u;
    memcpy(guard->text, rows, sizeof rows - 1u);
    CHECK(test, says(&screen, "):\nowner tools/guard/files.tsv\nreaders tools/checks/gate.toml\n(1 more protected files not shown)"));
}

CTEST_SUITE("run_tools_guard", {"without_a_list_nothing_is_known", t_without_a_list_nothing_is_known},
            {"none_is_said_only_of_what_was_compared", t_none_is_said_only_of_what_was_compared},
            {"the_protected_files_are_named", t_the_protected_files_are_named})
