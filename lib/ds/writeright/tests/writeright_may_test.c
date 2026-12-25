#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/ds/writeright/tests/writeright_kit.h"
#include "lib/ds/writeright/writeright.h"

enum { OURS = 7, OTHER = 8 };

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

static const writeright_kit_want yes = {.verdict = WRITERIGHT_YES};
static const writeright_kit_want not_yours = {.verdict = WRITERIGHT_NOT_YOURS};
static const writeright_kit_want bad_path = {.verdict = WRITERIGHT_BAD_PATH};
static const writeright_kit_want no_table = {.verdict = WRITERIGHT_NO_TABLE};
static const writeright_kit_want base_closed = {WRITERIGHT_CLOSED, "lib/base", WRITERIGHT_HEADERS};
static const writeright_kit_want base_taken = {WRITERIGHT_TAKEN, "lib/base", WRITERIGHT_HEADERS};

static writeright_table g_table;

static void plain(ctest_t *test, const char *folder, const char *path, writeright_kit_want want) {
    writeright_kit_facts facts = {.folder = folder, .path = path, .number = OURS};
    CHECK(test, writeright_kit_is(writeright_kit_ask(writeright_kit_table(), &facts), want));
}

static void with_open(ctest_t *test, writeright_open row, const char *path, writeright_kit_want want) {
    writeright_kit_facts facts = {.folder = "lib", .path = path, .opened = &row, .opened_count = 1, .number = OURS};
    CHECK(test, writeright_kit_is(writeright_kit_ask(writeright_kit_table(), &facts), want));
}

static writeright_answer ask_two(const writeright_open rows[2], uint64_t number, const char *path) {
    writeright_kit_facts facts = {.folder = "lib", .path = path, .opened = rows, .opened_count = 2, .number = number};
    return writeright_kit_ask(writeright_kit_table(), &facts);
}

static writeright_open open_of(const char *folder, uint64_t number) {
    return (writeright_open){core_str_from_cstr(folder), number};
}

static void t_a_path_below_a_folder_of_the_task_is_a_yes(ctest_t *test) {
    static const char *const paths[] = {"lib/ab/x.c", "lib/ab/c/d.c", "lib/ab", "lib/ab/a b.c", "lib/ab/...", "lib/ab/.x", "lib/ab/\xc3\xa9"};
    for (size_t index = 0; index < COUNT(paths); index++) plain(test, "lib/ab", paths[index], yes);
}

static void t_the_second_folder_of_a_task_counts_too(ctest_t *test) {
    const core_str_t folders[] = {{"lib/ab", 6}, {"docs", 4}};
    writeright_task task = {.folders = folders, .folder_count = 2, .number = OURS};
    CHECK(test, writeright_kit_is(writeright_may(writeright_kit_table(), &task, core_str_from_cstr("docs/x.md")), yes));
    CHECK(test, writeright_kit_is(writeright_may(writeright_kit_table(), &task, core_str_from_cstr("apps/x.md")), not_yours));
}

static void t_lib_ab_never_opens_lib_abc(ctest_t *test) {
    static const char *const paths[] = {"lib/abc/x.c", "lib/abc", "lib/ab.c", "lib/a"};
    for (size_t index = 0; index < COUNT(paths); index++) plain(test, "lib/ab", paths[index], not_yours);
    plain(test, "lib/ab/c", "lib/ab", not_yours);
}

static void t_a_task_above_a_closed_folder_does_not_open_it(ctest_t *test) {
    plain(test, "lib", "lib/base/core/str.h", base_closed);
    plain(test, "lib", "lib/mod/acts/catalog/x.h", (writeright_kit_want){WRITERIGHT_CLOSED, "lib/mod/acts/catalog", WRITERIGHT_EVENTS});
    plain(test, "lib", "lib/mod/acts/src/x.c", yes);
    plain(test, "gate", "gate", (writeright_kit_want){WRITERIGHT_CLOSED, "gate", WRITERIGHT_GATE});
    plain(test, "tools", "tools/evlock.py", (writeright_kit_want){WRITERIGHT_CLOSED, "tools/evlock.py", WRITERIGHT_GATE});
    plain(test, "tools", "tools/evlock.py.txt", yes);
}

static void t_a_folder_that_holds_a_closed_one_is_never_a_yes(ctest_t *test) {
    const writeright_kit_want lib = {WRITERIGHT_HOLDS, "lib", WRITERIGHT_HEADERS};
    plain(test, "lib", "lib", lib);
    with_open(test, open_of("lib/base", OURS), "lib", lib);
    plain(test, "lib", "lib/mod", (writeright_kit_want){WRITERIGHT_HOLDS, "lib/mod", WRITERIGHT_EVENTS});
    plain(test, "lib", "lib/mod/acts", (writeright_kit_want){WRITERIGHT_HOLDS, "lib/mod/acts", WRITERIGHT_EVENTS});
    plain(test, "tools", "tools", (writeright_kit_want){WRITERIGHT_HOLDS, "tools", WRITERIGHT_GATE});
    plain(test, "lib", "lib/mod/acts/x.c", yes);
    plain(test, "lib", "lib/rt", yes);
}

static void t_a_file_beside_the_star_folders_holds_nothing(ctest_t *test) {
    plain(test, "lib", "lib/mod/README.md", yes);
    plain(test, "lib", "lib/mod/a.b", yes);
    plain(test, "lib", "lib/mod/a.b/catalog/x.h", (writeright_kit_want){WRITERIGHT_CLOSED, "lib/mod/a.b/catalog", WRITERIGHT_EVENTS});
}

static void t_closed_is_said_before_not_yours(ctest_t *test) {
    plain(test, "lib/ab", "gate/rules/c.bzl", (writeright_kit_want){WRITERIGHT_CLOSED, "gate", WRITERIGHT_GATE});
}

static void t_only_exactly_this_folder_opens_it(ctest_t *test) {
    static const char *const others[] = {"lib/base/core", "lib", "lib/base/", "lib/bas"};
    for (size_t index = 0; index < COUNT(others); index++) {
        with_open(test, open_of(others[index], OURS), "lib/base/core/str.h", base_closed);
    }
    with_open(test, open_of("lib/mod/*/catalog", OURS), "lib/mod/acts/catalog/x.h",
              (writeright_kit_want){WRITERIGHT_CLOSED, "lib/mod/acts/catalog", WRITERIGHT_EVENTS});
    with_open(test, open_of("lib/base", OURS), "lib/base/core/str.h", yes);
}

static void t_two_tasks_cannot_both_open_a_closed_folder(ctest_t *test) {
    const writeright_open ours_first[] = {open_of("lib/base", OURS), open_of("lib/base", OTHER)};
    const writeright_open other_first[] = {open_of("lib/base", OTHER), open_of("lib/base", OURS)};
    CHECK(test, writeright_kit_is(ask_two(ours_first, OURS, "lib/base/x"), yes));
    CHECK(test, writeright_kit_is(ask_two(ours_first, OTHER, "lib/base/x"), base_taken));
    CHECK(test, writeright_kit_is(ask_two(other_first, OURS, "lib/base/x"), base_taken));
    CHECK(test, writeright_kit_is(ask_two(other_first, OTHER, "lib/base/x"), yes));
}

static void t_each_star_folder_is_opened_alone(ctest_t *test) {
    const writeright_kit_want looks_taken = {WRITERIGHT_TAKEN, "lib/mod/looks/catalog", WRITERIGHT_EVENTS};
    const writeright_open rows[] = {open_of("lib/mod/acts/catalog", OURS), open_of("lib/mod/looks/catalog", OTHER)};
    CHECK(test, writeright_kit_is(ask_two(rows, OURS, "lib/mod/acts/catalog/x.h"), yes));
    CHECK(test, writeright_kit_is(ask_two(rows, OURS, "lib/mod/looks/catalog/x.h"), looks_taken));
    CHECK(test, writeright_kit_is(ask_two(rows, OTHER, "lib/mod/looks/catalog/x.h"), yes));
}

static void t_an_open_folder_must_also_be_in_the_task(ctest_t *test) {
    writeright_open row = open_of("lib/base", OURS);
    writeright_kit_facts facts = {.folder = "lib/ab", .path = "lib/base/x", .opened = &row, .opened_count = 1, .number = OURS};
    CHECK(test, writeright_kit_is(writeright_kit_ask(writeright_kit_table(), &facts), not_yours));
}

static void t_a_task_without_a_number_opens_nothing(ctest_t *test) {
    writeright_open row = open_of("lib/base", 0);
    writeright_kit_facts facts = {.folder = "lib", .path = "lib/base/x", .opened = &row, .opened_count = 1};
    CHECK(test, writeright_kit_is(writeright_kit_ask(writeright_kit_table(), &facts), base_taken));
    facts.opened_count = 0;
    CHECK(test, writeright_kit_is(writeright_kit_ask(writeright_kit_table(), &facts), base_closed));
}

static void t_a_path_under_two_rows_needs_both(ctest_t *test) {
    writeright_open row = open_of("lib", OURS);
    writeright_kit_facts facts = {.folder = "lib", .path = "lib/x", .opened = &row, .opened_count = 1, .number = OURS};
    CHECK_EQ_U64(test, writeright_read(core_str_from_cstr("lib headers\nlib/base gate\n"), &g_table), 0);
    CHECK(test, writeright_kit_is(writeright_kit_ask(&g_table, &facts), yes));
    facts.path = "lib/base/x";
    CHECK(test, writeright_kit_is(writeright_kit_ask(&g_table, &facts), (writeright_kit_want){WRITERIGHT_CLOSED, "lib/base", WRITERIGHT_GATE}));
}

static void t_a_path_that_is_none_is_refused(ctest_t *test) {
    static const char *const paths[] = {"",         "/lib/x", "lib/",    "lib//x", "lib/../gate", "..",
                                        ".",        "lib/./x", "lib/*",  "lib/a*b", "lib/\n",     "lib/\x1f",
                                        "lib/\x7f"};
    const core_str_t folder = {"lib", 3};
    writeright_task task = {.folders = &folder, .folder_count = 1, .number = OURS};
    for (size_t index = 0; index < COUNT(paths); index++) plain(test, "lib", paths[index], bad_path);
    CHECK(test, writeright_kit_is(writeright_may(writeright_kit_table(), &task, (core_str_t){"lib/x\0y", 7}), bad_path));
}

static void t_a_folder_of_the_task_that_is_none_gives_nothing(ctest_t *test) {
    static const char *const folders[] = {"", "/", "lib/", "*", "lib/*", "..", "lib//ab"};
    writeright_task task = {.number = OURS};
    for (size_t index = 0; index < COUNT(folders); index++) plain(test, folders[index], "lib/ab/x.c", not_yours);
    CHECK(test, writeright_kit_is(writeright_may(writeright_kit_table(), &task, core_str_from_cstr("lib/ab/x.c")), not_yours));
}

static void t_without_a_table_nothing_is_allowed(ctest_t *test) {
    writeright_kit_facts facts = {.folder = "lib", .path = "lib/ab/x.c", .number = OURS};
    g_table = (writeright_table){.count = 0};
    CHECK(test, writeright_kit_is(writeright_kit_ask(&g_table, &facts), no_table));
    g_table = *writeright_kit_table();
    g_table.count = WRITERIGHT_ROWS + 1;
    CHECK(test, writeright_kit_is(writeright_kit_ask(&g_table, &facts), no_table));
}

CTEST_SUITE("writeright_may",
            {"a_path_below_a_folder_of_the_task_is_a_yes", t_a_path_below_a_folder_of_the_task_is_a_yes},
            {"the_second_folder_of_a_task_counts_too", t_the_second_folder_of_a_task_counts_too},
            {"lib_ab_never_opens_lib_abc", t_lib_ab_never_opens_lib_abc},
            {"a_task_above_a_closed_folder_does_not_open_it", t_a_task_above_a_closed_folder_does_not_open_it},
            {"a_folder_that_holds_a_closed_one_is_never_a_yes", t_a_folder_that_holds_a_closed_one_is_never_a_yes},
            {"a_file_beside_the_star_folders_holds_nothing", t_a_file_beside_the_star_folders_holds_nothing},
            {"closed_is_said_before_not_yours", t_closed_is_said_before_not_yours},
            {"only_exactly_this_folder_opens_it", t_only_exactly_this_folder_opens_it},
            {"two_tasks_cannot_both_open_a_closed_folder", t_two_tasks_cannot_both_open_a_closed_folder},
            {"each_star_folder_is_opened_alone", t_each_star_folder_is_opened_alone},
            {"an_open_folder_must_also_be_in_the_task", t_an_open_folder_must_also_be_in_the_task},
            {"a_task_without_a_number_opens_nothing", t_a_task_without_a_number_opens_nothing},
            {"a_path_under_two_rows_needs_both", t_a_path_under_two_rows_needs_both},
            {"a_path_that_is_none_is_refused", t_a_path_that_is_none_is_refused},
            {"a_folder_of_the_task_that_is_none_gives_nothing", t_a_folder_of_the_task_that_is_none_gives_nothing},
            {"without_a_table_nothing_is_allowed", t_without_a_table_nothing_is_allowed})
