#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/guard/tests/guard_kit.h"

enum { MANY_BYTES = 2 * GUARD_PATHS + 3 };

static char g_many[MANY_BYTES];
static char g_large[GUARD_PATHS_BYTES + 2];

static void t_no_answer_is_the_owner(ctest_t *test) {
    static char program[] = "guard";
    static char here[] = ".";
    static char option[] = "--changed";
    static char nowhere[] = "no/such/place";
    char *no_old[] = {program, nowhere, here, option, here};
    char *no_new[] = {program, here, nowhere, option, here};
    char *no_paths[] = {program, here, here, option, nowhere};
    CHECK_EQ_I64(test, guard_kit_words(5, no_old), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("the owner must agree"));
    CHECK_EQ_I64(test, guard_kit_words(5, no_new), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("the owner must agree"));
    CHECK_EQ_I64(test, guard_kit_words(5, no_paths), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("the owner must agree"));
}

static void t_wrong_words_give_no_answer(ctest_t *test) {
    static char program[] = "guard";
    static char here[] = ".";
    static char option[] = "--chnaged";
    char *words[] = {program, here, here, option, here};
    CHECK_EQ_I64(test, guard_kit_words(5, words), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("usage: "));
    CHECK_EQ_I64(test, guard_kit_words(3, words), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("usage: "));
}

static void t_a_list_of_paths_that_may_be_broken_gives_no_answer(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("free.c", "a\n", "b\n"));
    CHECK_EQ_I64(test, guard_kit_run("free.c\n"), GUARD_NOBODY);
    CHECK_EQ_I64(test, guard_kit_run(""), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("empty"));
    CHECK_EQ_I64(test, guard_kit_run("free.c\nfree"), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("line end"));
}

static void t_a_path_in_neither_folder_gives_no_answer(ctest_t *test) {
    static const char *const wrong[] = {"free.c\nshut.tzv\n", "\"free.c\"\n", "free.c\r\n", "\n", "../old/free.c\n", "./free.c\n", "/free.c\n", "free.c/\n"};
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("free.c", "a\n", "b\n"));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_I64(test, guard_kit_run(wrong[index]), GUARD_NO_ANSWER);
        CHECK(test, guard_kit_err(index == 0 ? "path number 2;" : "path number 1;"));
    }
}

static void t_the_worst_file_decides_and_stands_first(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("free.c", "a\n", "b\n"));
    CHECK(test, guard_kit_both("shut.tsv", "a\n", "a\nb\n"));
    CHECK(test, guard_kit_both("open.tsv", "a\n", "a\nb\n"));
    CHECK_EQ_I64(test, guard_kit_run("free.c\nshut.tsv\n"), GUARD_TWO_READERS);
    CHECK_EQ_I64(test, guard_kit_run("open.tsv\nfree.c\nshut.tsv\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, guard_kit_run("free.c\nshut.tsv\nopen.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("the owner\topen.tsv\tlooser: it lets more through or asks for less\n"
                              "two readers\tshut.tsv\tstricter\n"
                              "nobody\tfree.c\tnot protected\n"
                              "answer\tthe owner\t2 protected of 3 changed\n"));
}

static void t_the_judge_lands_alone(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("gate/pin", "a\n", "b\n"));
    CHECK(test, guard_kit_both("open.tsv", "a\n", "a\nb\n"));
    CHECK_EQ_I64(test, guard_kit_run("gate\n"), GUARD_JUDGE_ALONE);
    CHECK(test, guard_kit_out("the judge alone\tgate\tit belongs to the judge\n"));
    CHECK(test, guard_kit_out("needed\tthe old judge") && guard_kit_out("needed\tthe new judge"));
    CHECK(test, !guard_kit_out("needed\ttake the files"));
    CHECK_EQ_I64(test, guard_kit_run("gate\nopen.tsv\n"), GUARD_JUDGE_ALONE);
    CHECK(test, guard_kit_out("needed\ttake the files"));
    CHECK(test, guard_kit_out("the owner\topen.tsv"));
}

static void t_the_list_from_before_the_change_counts(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_put(GUARD_KIT_NEW, guard_list_path, "shut.tsv\tlines_shut\n"));
    CHECK(test, guard_kit_both("open.tsv", "a\n", "a\nb\n"));
    CHECK_EQ_I64(test, guard_kit_run("open.tsv\n"), GUARD_OWNER);
    CHECK_EQ_I64(test, guard_kit_run("tools/guard/files.tsv\n"), GUARD_OWNER);
}

static void t_the_change_that_brings_the_list_asks_the_owner(ctest_t *test) {
    CHECK(test, guard_kit_begin(NULL));
    CHECK(test, guard_kit_put(GUARD_KIT_NEW, guard_list_path, guard_kit_list));
    CHECK(test, guard_kit_both("free.c", "a\n", "b\n"));
    CHECK_EQ_I64(test, guard_kit_run("free.c\ntools/guard/files.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("the owner\tfree.c\tnot known: before the change there is no good tools/guard/files.tsv\n"));
}

static void t_a_list_with_a_bad_line_asks_the_owner(ctest_t *test) {
    CHECK(test, guard_kit_begin("shut.tsv\tlines_sut\n"));
    CHECK(test, guard_kit_both("free.c", "a\n", "b\n"));
    CHECK_EQ_I64(test, guard_kit_run("free.c\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("no good tools/guard/files.tsv"));
}

static void t_more_than_16384_paths_give_no_answer(ctest_t *test) {
    for (size_t index = 0; index + 1 < sizeof g_many; index++) g_many[index] = index % 2 == 0 ? 'x' : '\n';
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("x", "a\n", "b\n"));
    CHECK_EQ_I64(test, guard_kit_run(g_many), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("16384"));
    g_many[(size_t)2 * GUARD_PATHS] = '\0';
    CHECK_EQ_I64(test, guard_kit_run(g_many), GUARD_NOBODY);
    CHECK(test, guard_kit_out("answer\tnobody\t0 protected of 16384 changed\n"));
}

static void t_a_list_of_paths_over_4_mib_gives_no_answer(ctest_t *test) {
    for (size_t index = 0; index + 1 < sizeof g_large; index++) g_large[index] = '\n';
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK_EQ_I64(test, guard_kit_run(g_large), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("4 MiB"));
    g_large[GUARD_PATHS_BYTES] = '\0';
    CHECK_EQ_I64(test, guard_kit_run(g_large), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("path number 1;"));
}

static void t_an_answer_that_nobody_can_read_is_no_answer(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("free.c", "a\n", "b\n"));
    guard_kit_deaf(true);
    CHECK_EQ_I64(test, guard_kit_run("free.c\n"), GUARD_NO_ANSWER);
    CHECK(test, guard_kit_err("guard: the output cannot be written; no answer, so the owner must agree\n"));
    guard_kit_deaf(false);
    CHECK_EQ_I64(test, guard_kit_run("free.c\n"), GUARD_NOBODY);
}

static void t_a_path_cannot_draw_on_the_screen(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("a\033[2Jb\tc", "a\n", "b\n"));
    CHECK_EQ_I64(test, guard_kit_run("a\033[2Jb\tc\n"), GUARD_NOBODY);
    CHECK(test, guard_kit_out("nobody\ta?[2Jb?c\tnot protected\n"));
}

CTEST_SUITE("guard_answer",
            {"no_answer_is_the_owner", t_no_answer_is_the_owner},
            {"wrong_words_give_no_answer", t_wrong_words_give_no_answer},
            {"a_list_of_paths_that_may_be_broken_gives_no_answer", t_a_list_of_paths_that_may_be_broken_gives_no_answer},
            {"a_path_in_neither_folder_gives_no_answer", t_a_path_in_neither_folder_gives_no_answer},
            {"the_worst_file_decides_and_stands_first", t_the_worst_file_decides_and_stands_first},
            {"the_judge_lands_alone", t_the_judge_lands_alone},
            {"the_list_from_before_the_change_counts", t_the_list_from_before_the_change_counts},
            {"the_change_that_brings_the_list_asks_the_owner", t_the_change_that_brings_the_list_asks_the_owner},
            {"a_list_with_a_bad_line_asks_the_owner", t_a_list_with_a_bad_line_asks_the_owner},
            {"more_than_16384_paths_give_no_answer", t_more_than_16384_paths_give_no_answer},
            {"a_list_of_paths_over_4_mib_gives_no_answer", t_a_list_of_paths_over_4_mib_gives_no_answer},
            {"an_answer_that_nobody_can_read_is_no_answer", t_an_answer_that_nobody_can_read_is_no_answer},
            {"a_path_cannot_draw_on_the_screen", t_a_path_cannot_draw_on_the_screen})
