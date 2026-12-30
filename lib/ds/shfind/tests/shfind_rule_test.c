#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shfind/tests/shfind_kit.h"

enum { PLACES = 200, WIDE = 400 };

static shfind_kit_said g_said;

static void answers(ctest_t *test, const shfind_kit_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        shfind_kit_tree(rows[index].words, &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHFIND_DONE ? rows[index].words : "not done", rows[index].words);
        CHECK_EQ_STR(test, g_said.output, rows[index].output);
    }
}

static void t_exit_code_1_means_nothing_found(ctest_t *test) {
    static const char *const nothing[] = {"grep~nothing", "grep~-c~nothing", "grep~-q~nothing", "grep~-v~n", "rg~nothing", "rg~-c~nothing",
        "rg~nothing~-"};
    static const char *const something[] = {"grep~not", "grep~-c~not", "grep~-q~not", "grep~-v~not", "rg~not", "rg~-c~not", "rg~not~-"};
    core_str_t input = core_str_from_cstr("not here\nand no more\n");
    CHECK(test, shfind_kit_open());
    for (size_t index = 0; index < sizeof nothing / sizeof nothing[0]; index++) {
        shfind_kit_pipe(nothing[index], input, &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHFIND_DONE && g_said.exit_code == 1 ? nothing[index] : "another exit code", nothing[index]);
        CHECK_EQ_U64(test, g_said.errors_length, 0);
        shfind_kit_pipe(something[index], input, &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHFIND_DONE && g_said.exit_code == 0 ? something[index] : "another exit code", something[index]);
    }
    shfind_kit_tree("grep~-r~nothing", &g_said);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_U64(test, g_said.output_length, 0);
    shfind_kit_tree("rg~nothing", &g_said);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
}

static void t_the_lines_without_the_word_are_counted(ctest_t *test) {
    core_str_t input = core_str_from_cstr("a count\nno\nno\ncount\nno\n");
    CHECK(test, shfind_kit_open());
    shfind_kit_pipe("grep~-c~count", input, &g_said);
    CHECK_EQ_STR(test, g_said.output, "2\n");
    shfind_kit_pipe("grep~-vc~count", input, &g_said);
    CHECK_EQ_STR(test, g_said.output, "3\n");
    shfind_kit_pipe("grep~-c~-v~c.*t", input, &g_said);
    CHECK_EQ_STR(test, g_said.output, "3\n");
}

static void t_a_word_is_found_at_every_place(ctest_t *test) {
    static const char *const lines[] = {"grep~-c~Zebra", "grep~-c~-i~zEBRA", "grep~-c~Zebr[a]", "grep~-c~-e~nothing~-e~Zebra", "grep~-c~-F~Zebra"};
    static char text[WIDE];
    CHECK(test, shfind_kit_open());
    for (size_t place = 0; place < PLACES; place++) {
        memset(text, 'e', sizeof text);
        memcpy(text + place, "Zebra", 5);
        for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
            shfind_kit_pipe(lines[index], (core_str_t){text, place + 5u}, &g_said);
            CHECK_EQ_STR(test, g_said.output, "1\n");
            shfind_kit_pipe(lines[index], (core_str_t){text, place + 4u}, &g_said);
            CHECK_EQ_STR(test, g_said.output, "0\n");
        }
    }
}

static void t_what_may_be_missing_is_not_looked_for(ctest_t *test) {
    static const shfind_kit_row rows[] = {{"grep~-E~-c~abx*", "1\n"}, {"grep~-E~-c~ab(xyz)*c", "1\n"}, {"grep~-E~-c~abc+*", "1\n"},
        {"grep~-E~-c~a(longer|bc)", "1\n"}, {"grep~-E~-c~abxyz?|b", "1\n"}, {"grep~-c~abc\\(xyz\\)\\?", "1\n"},
        {"grep~-c~abcxy\\{0,1\\}", "0\n"}, {"grep~-c~abc\303\274*", "1\n"}, {"grep~-c~[xyz]*abc", "1\n"}, {"grep~-E~-c~abc{0,3}", "1\n"},
        {"grep~-c~\\bab", "1\n"}, {"grep~-c~abcdefg*", "0\n"}};
    core_str_t input = core_str_from_cstr("abc\n");
    CHECK(test, shfind_kit_open());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        shfind_kit_pipe(rows[index].words, input, &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHFIND_DONE && strcmp(g_said.output, rows[index].output) == 0 ? rows[index].words : "another count",
            rows[index].words);
    }
}

static void t_more_ways_than_keys_are_all_tried(ctest_t *test) {
    core_str_t input = core_str_from_cstr("one\ntwo\nten\nsix\n");
    CHECK(test, shfind_kit_open());
    shfind_kit_pipe("grep~-c~-E~aa|bb|cc|dd|ee|ff|gg|two", input, &g_said);
    CHECK_EQ_STR(test, g_said.output, "1\n");
    shfind_kit_pipe("grep~-c~-E~aa|bb|cc|dd|ee|ff|gg|hh|two|ten", input, &g_said);
    CHECK_EQ_STR(test, g_said.output, "2\n");
    shfind_kit_pipe("grep~-cF~-e~a word that is longer than one key can hold, by far~-e~six", input, &g_said);
    CHECK_EQ_STR(test, g_said.output, "1\n");
    shfind_kit_pipe("grep~-c~a word that is longer than one key can hold", core_str_from_cstr("a word that is longer than one key can\n"), &g_said);
    CHECK_EQ_STR(test, g_said.output, "0\n");
}

static void t_a_change_of_the_workspace_is_searched(ctest_t *test) {
    static const shfind_kit_row rows[] = {{"grep~-r~badger", "lib/new.c:badger\n"}, {"rg~badger", "lib/new.c:badger\n"},
        {"grep~int~lib.c", ""}};
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("lib/new.c", TREEROWS_PLAIN, core_str_from_cstr("badger\n")));
    CHECK(test, shfind_kit_set("lib.c", TREEROWS_GONE, (core_str_t){0}));
    answers(test, rows, sizeof rows / sizeof rows[0]);
    CHECK_EQ_U64(test, g_said.exit_code, 2);
    CHECK_EQ_STR(test, g_said.errors, "grep: lib.c: No such file or directory\n");
}

static void t_another_repository_is_an_empty_folder(ctest_t *test) {
    static const shfind_kit_row rows[] = {{"grep~-rl~count~bin~sub", "bin/run.sh\n"}, {"rg~--files~bin~sub", "bin/run.sh\n"},
        {"rg~--files~-g~s*", "odd/signs\n"}};
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("sub", TREEROWS_REPOSITORY, (core_str_t){0}));
    answers(test, rows, sizeof rows / sizeof rows[0]);
    shfind_kit_tree("grep~count~sub", &g_said);
    CHECK_EQ_STR(test, g_said.errors, "grep: sub: Is a directory\n");
}

static void t_the_types_of_rg(ctest_t *test) {
    static const char *const names[] = {"a.H", "a.c.in", "a.cats", "a.pyi", "a.mdx", "a.zsh", ".bashrc", "profile", "x.bashrc", "a.cc", "a.pyc", ".env",
        "x.env"};
    static const shfind_kit_row rows[] = {{"rg~-l~-tc~zebra", "a.H\na.c.in\na.cats\n"}, {"rg~-l~-tpy~-tmd~zebra", "a.mdx\na.pyi\n"},
        {"rg~-l~-tsh~zebra", ".bashrc\n.env\na.zsh\nprofile\nx.bashrc\nx.env\n"}};
    CHECK(test, shfind_kit_open());
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++)
        CHECK(test, shfind_kit_set(names[index], TREEROWS_PLAIN, core_str_from_cstr("zebra\n")));
    answers(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_glob_takes_whole_signs(ctest_t *test) {
    static const shfind_kit_row rows[] = {{"grep~-rl~--include=?.c~zebra", "\303\274.c\n"}, {"grep~-rl~--include=[!a].c~zebra", "\303\274.c\n"},
        {"grep~-rl~--include=??.c~zebra", ""}, {"rg~-l~-g~?.c~zebra", "\303\274.c\n"}, {"rg~-l~-g~*\\.c~zebra", "\303\274.c\n"}};
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("\303\274.c", TREEROWS_PLAIN, core_str_from_cstr("zebra\n")));
    answers(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_the_help_tells_the_order(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    shfind_kit_tree("rg~--help", &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK(test, strstr(g_said.output, "sorted by path") != NULL);
    shfind_kit_tree("grep~-n~--help", &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    CHECK(test, strstr(g_said.output, "in the byte order") != NULL);
}

static void t_the_words_we_know(ctest_t *test) {
    CHECK(test, shfind_knows(core_str_from_cstr("grep")));
    CHECK(test, shfind_knows(core_str_from_cstr("rg")));
    CHECK(test, !shfind_knows(core_str_from_cstr("egrep")));
    CHECK(test, !shfind_knows(core_str_from_cstr("")));
}

CTEST_SUITE("shfind_rule", {"exit_code_1_means_nothing_found", t_exit_code_1_means_nothing_found},
    {"the_lines_without_the_word_are_counted", t_the_lines_without_the_word_are_counted},
    {"a_word_is_found_at_every_place", t_a_word_is_found_at_every_place},
    {"what_may_be_missing_is_not_looked_for", t_what_may_be_missing_is_not_looked_for},
    {"more_ways_than_keys_are_all_tried", t_more_ways_than_keys_are_all_tried},
    {"a_change_of_the_workspace_is_searched", t_a_change_of_the_workspace_is_searched},
    {"another_repository_is_an_empty_folder", t_another_repository_is_an_empty_folder}, {"the_types_of_rg", t_the_types_of_rg},
    {"a_glob_takes_whole_signs", t_a_glob_takes_whole_signs}, {"the_help_tells_the_order", t_the_help_tells_the_order},
    {"the_words_we_know", t_the_words_we_know})
