#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/writeright/tests/writeright_kit.h"
#include "lib/ds/writeright/writeright.h"

enum { OURS = 7, OWN_ROWS = 21, LINES_ROOM = 1024 };

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

typedef struct path_row {
    const char *path;
    writeright_kind kind;
} path_row;

static writeright_table g_table;
static char g_lines[LINES_ROOM];

static uint32_t read_text(const char *text) {
    memset(&g_table, 0xff, sizeof g_table);
    return writeright_read(core_str_from_cstr(text), &g_table);
}

static void t_a_good_table_is_read(ctest_t *test) {
    const writeright_table *four = writeright_kit_table();
    CHECK_EQ_U64(test, read_text("gate gate\nlib/base headers\nlib/mod/*/catalog events\ntools/locker.py gate\n"), 0);
    CHECK_EQ_U64(test, g_table.count, four->count);
    for (uint32_t index = 0; index < four->count; index++) {
        CHECK(test, core_str_eq(g_table.rows[index].folder, four->rows[index].folder));
        CHECK_EQ_U64(test, g_table.rows[index].kind, four->rows[index].kind);
    }
}

static void refused(ctest_t *test, const char *text, uint32_t line) {
    CHECK_EQ_U64(test, read_text(text), line);
    CHECK_EQ_U64(test, g_table.count, 0);
}

static void t_a_wrong_line_refuses_the_whole_table(ctest_t *test) {
    static const char *const first[] = {"",             "gate gate",    "gate  gate\n",  " gate gate\n",  "gate door\n",
                                        "gate gate\r\n", "gate gate \n", "/gate gate\n", "gate/ gate\n", "lib/a*b gate\n"};
    static const char *const second[] = {"gate gate\n\n", "gate gate\nlib/base\n", "gate gate\nlib/../x gate\n", "gate gate\ngate build\n",
                                         "gate gate\nlib gate"};
    for (size_t index = 0; index < COUNT(first); index++) refused(test, first[index], 1);
    for (size_t index = 0; index < COUNT(second); index++) refused(test, second[index], 2);
}

static const char *many_lines(uint32_t count) {
    core_buf_t lines;
    (void)core_buf_init(&lines, g_lines, sizeof g_lines);
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_char(&lines, 'a');
        core_buf_put_u64(&lines, index);
        core_buf_put_str(&lines, core_str_from_cstr(" gate\n"));
    }
    return core_buf_cstr(&lines);
}

static void t_there_is_room_for_64_rows(ctest_t *test) {
    CHECK_EQ_U64(test, read_text(many_lines(WRITERIGHT_ROWS)), 0);
    CHECK_EQ_U64(test, g_table.count, WRITERIGHT_ROWS);
    refused(test, many_lines(WRITERIGHT_ROWS + 1), WRITERIGHT_ROWS + 1);
}

static writeright_answer own_answer(const char *path) {
    static const core_str_t folders[] = {{"lib", 3}, {"systems", 7}, {"tools", 5}};
    writeright_task task = {.folders = folders, .folder_count = COUNT(folders), .number = OURS};
    return writeright_may(&g_table, &task, core_str_from_cstr(path));
}

static void t_our_own_list_closes_what_it_should(ctest_t *test) {
    static const path_row closed[] = {{".buckconfig", WRITERIGHT_TOOLCHAIN},
                                      {".buckroot", WRITERIGHT_BUILD},
                                      {".github/ci/test.sh", WRITERIGHT_BUILD},
                                      {".gitmodules", WRITERIGHT_GATE},
                                      {"gate/rules/c.bzl", WRITERIGHT_GATE},
                                      {"lib/base/core/str.h", WRITERIGHT_HEADERS},
                                      {"lib/rt/evcontract/x.h", WRITERIGHT_HEADERS},
                                      {"lib/rt/evdecl/evdecl.h", WRITERIGHT_HEADERS},
                                      {"lib/ds/writeright/closed.txt", WRITERIGHT_GATE},
                                      {"lib/mod/acts/catalog/acts.lock", WRITERIGHT_EVENTS},
                                      {"systems/money/bank/catalog/bank.lock", WRITERIGHT_EVENTS},
                                      {"systems/money/foreign/BUCK", WRITERIGHT_EVENTS},
                                      {"tools/debt/x", WRITERIGHT_GATE},
                                      {"tools/debtpolicy.sh", WRITERIGHT_GATE}};
    CHECK_EQ_U64(test, writeright_closed(&g_table), 0);
    CHECK_EQ_U64(test, g_table.count, OWN_ROWS);
    for (size_t index = 0; index < COUNT(closed); index++) {
        writeright_answer answer = own_answer(closed[index].path);
        CHECK_EQ_U64(test, answer.verdict, WRITERIGHT_CLOSED);
        CHECK_EQ_U64(test, answer.kind, closed[index].kind);
    }
}

static void t_our_own_list_holds_the_folders_above(ctest_t *test) {
    CHECK_EQ_U64(test, writeright_closed(&g_table), 0);
    CHECK(test, writeright_kit_is(own_answer("lib/rt"), (writeright_kit_want){WRITERIGHT_HOLDS, "lib/rt", WRITERIGHT_HEADERS}));
    CHECK(test, writeright_kit_is(own_answer("systems/money/bank"), (writeright_kit_want){WRITERIGHT_HOLDS, "systems/money/bank", WRITERIGHT_EVENTS}));
}

static void t_our_own_list_leaves_the_rest_open(ctest_t *test) {
    static const char *const paths[] = {"lib/mod/acts/src/x.c", "lib/rt/evcat/x.c", "tools/lake/usage/BUCK", "systems/money/bank/bankbook/x.c",
                                        "systems/money/README.md"};
    CHECK_EQ_U64(test, writeright_closed(&g_table), 0);
    for (size_t index = 0; index < COUNT(paths); index++) {
        CHECK(test, writeright_kit_is(own_answer(paths[index]), (writeright_kit_want){.verdict = WRITERIGHT_YES}));
    }
}

CTEST_SUITE("writeright_read",
            {"a_good_table_is_read", t_a_good_table_is_read},
            {"a_wrong_line_refuses_the_whole_table", t_a_wrong_line_refuses_the_whole_table},
            {"there_is_room_for_64_rows", t_there_is_room_for_64_rows},
            {"our_own_list_closes_what_it_should", t_our_own_list_closes_what_it_should},
            {"our_own_list_holds_the_folders_above", t_our_own_list_holds_the_folders_above},
            {"our_own_list_leaves_the_rest_open", t_our_own_list_leaves_the_rest_open})
