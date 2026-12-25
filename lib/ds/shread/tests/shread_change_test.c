#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shread/tests/shread_kit.h"

enum { BUDGET = 4096 };

static shread_kit_said g_said;

static const shread_kit_row g_before[] = {
    {"cat|a.txt", "one\ntwo\nthree\n"},
    {"head|-n|1|a.txt", "one\n"},
    {"tail|-n|1|a.txt", "three\n"},
    {"wc|a.txt", " 3  3 14 a.txt\n"},
    {"nl|-ba|a.txt", "     1\tone\n     2\ttwo\n     3\tthree\n"},
    {"ls|-l|a.txt", "-rw-r--r-- 1 agent agent 14 Jan  1  1970 a.txt\n"},
    {"stat|-c|%s|a.txt", "14\n"},
    {"find|a.txt|-type|f", "a.txt\n"},
};

static const shread_kit_row g_after[] = {
    {"cat|a.txt", "new one\nend\n"},
    {"head|-n|1|a.txt", "new one\n"},
    {"tail|-n|1|a.txt", "end\n"},
    {"wc|a.txt", " 2  3 12 a.txt\n"},
    {"nl|-ba|a.txt", "     1\tnew one\n     2\tend\n"},
    {"ls|-l|a.txt", "-rwxr-xr-x 1 agent agent 12 Jan  1  1970 a.txt\n"},
    {"stat|-c|%s|a.txt", "12\n"},
    {"cat|again", "new one\nend\n"},
};

static void answers(ctest_t *test, const shread_kit_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        shread_kit_asked asked = {rows[index].words, {NULL, 0}, false, BUDGET, SHREAD_KIT_ROOM};
        shread_kit_run(&asked, &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHREAD_DONE ? rows[index].words : "not done", rows[index].words);
        CHECK_EQ_STR(test, g_said.output, rows[index].output);
    }
}

static void exits(ctest_t *test, const char *words, uint8_t code) {
    shread_kit_asked asked = {words, {NULL, 0}, false, BUDGET, SHREAD_KIT_ROOM};
    shread_kit_run(&asked, &g_said);
    CHECK_EQ_STR(test, g_said.answer == SHREAD_DONE && g_said.exit_code == code ? words : "another answer", words);
}

static void t_a_file_changed_in_the_workspace_is_shown_changed(ctest_t *test) {
    CHECK(test, shread_kit_open());
    answers(test, g_before, sizeof g_before / sizeof g_before[0]);
    exits(test, "test|-x|a.txt", 1);
    exits(test, "[|-L|a.txt|]", 1);
    CHECK(test, shread_kit_set("a.txt", TREEROWS_EXECUTABLE, "new one\nend\n"));
    answers(test, g_after, sizeof g_after / sizeof g_after[0]);
    exits(test, "test|-x|a.txt", 0);
    CHECK(test, shread_kit_set("a.txt", TREEROWS_LINK, "lib.c"));
    answers(test, &(shread_kit_row){"find|a.txt|-type|l", "a.txt\n"}, 1);
    exits(test, "[|-L|a.txt|]", 0);
}

static void t_a_new_file_and_its_folders_are_shown(ctest_t *test) {
    static const shread_kit_row rows[] = {
        {"ls|lib", "deep\nnew\none.c\nway\n"},
        {"find|lib/new", "lib/new\nlib/new/one\nlib/new/one/a.c\n"},
        {"ls|-R|lib/new", "lib/new:\none\n\nlib/new/one:\na.c\n"},
        {"ls|-ld|lib", "drwxr-xr-x 5 agent agent 4096 Jan  1  1970 lib\n"},
        {"cat|lib/new/one/a.c", "int a;\n"},
    };
    CHECK(test, shread_kit_open());
    CHECK(test, shread_kit_set("lib/new/one/a.c", TREEROWS_PLAIN, "int a;\n"));
    answers(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_deleted_file_is_not_there(ctest_t *test) {
    static const shread_kit_row rows[] = {
        {"ls|lib/deep", "two.c\n"},
        {"find|lib/deep", "lib/deep\nlib/deep/two.c\n"},
        {"ls|lib/deep/er", ""},
        {"cat|lib/way/last.h", ""},
    };
    CHECK(test, shread_kit_open());
    CHECK(test, shread_kit_set("lib/deep/er/last.h", TREEROWS_GONE, ""));
    answers(test, rows, sizeof rows / sizeof rows[0]);
    CHECK_EQ_STR(test, g_said.errors, "cat: lib/way/last.h: No such file or directory\n");
    CHECK_EQ_I64(test, g_said.exit_code, 1);
}

static void t_a_file_takes_whole_blocks(ctest_t *test) {
    static const shread_kit_row full = {"ls|-l|lib-a", "total 4\n-rw-r--r-- 1 agent agent 4096 Jan  1  1970 one.c\n"};
    static const shread_kit_row above = {"ls|-l|lib-a", "total 8\n-rw-r--r-- 1 agent agent 4097 Jan  1  1970 one.c\n"};
    static char text[BUDGET + 2];
    CHECK(test, shread_kit_open());
    memset(text, 'x', BUDGET);
    CHECK(test, shread_kit_set("lib-a/one.c", TREEROWS_PLAIN, text));
    answers(test, &full, 1);
    text[BUDGET] = 'x';
    CHECK(test, shread_kit_set("lib-a/one.c", TREEROWS_PLAIN, text));
    answers(test, &above, 1);
}

static void t_the_links_of_a_named_folder_widen_the_column(ctest_t *test) {
    static const char *const files[] = {"many/a/x", "many/b/x", "many/c/x", "many/d/x", "many/e/x", "many/f/x", "many/g/x", "many/h/x"};
    static const shread_kit_row named = {"ls|-ld|empty|many",
                                         "-rw-r--r--  1 agent agent    0 Jan  1  1970 empty\n"
                                         "drwxr-xr-x 10 agent agent 4096 Jan  1  1970 many\n"};
    static const char *const first = "-rw-r--r--  1 agent agent    0 Jan  1  1970 empty\n\nmany:\ntotal 32\ndrwxr-xr-x 2 agent agent 4096 Jan ";
    shread_kit_asked asked = {"ls|-l|empty|many", {NULL, 0}, false, BUDGET, SHREAD_KIT_ROOM};
    CHECK(test, shread_kit_open());
    for (size_t index = 0; index < sizeof files / sizeof files[0]; index++) CHECK(test, shread_kit_set(files[index], TREEROWS_PLAIN, "x"));
    answers(test, &named, 1);
    shread_kit_run(&asked, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_DONE);
    g_said.output[strlen(first)] = 0;
    CHECK_EQ_STR(test, g_said.output, first);
}

CTEST_SUITE("shread_change", {"a_file_changed_in_the_workspace_is_shown_changed", t_a_file_changed_in_the_workspace_is_shown_changed},
            {"a_new_file_and_its_folders_are_shown", t_a_new_file_and_its_folders_are_shown},
            {"the_links_of_a_named_folder_widen_the_column", t_the_links_of_a_named_folder_widen_the_column},
            {"a_file_takes_whole_blocks", t_a_file_takes_whole_blocks},
            {"a_deleted_file_is_not_there", t_a_deleted_file_is_not_there})
