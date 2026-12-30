#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "lib/ds/guardfiles/tests/guardfiles_kit.h"

enum { LONG_LIST = 8192 };

static const char list[] = "# what is protected\n\nlimits/open.tsv\tlines_open\nlimits\tlines_shut\nci/\tsealed\ngate/pin\tjudge\n";

static guardfiles_answer one(const char *text, const char *path, const char *before, const char *after) {
    guardfiles_change change = guardfiles_kit_change(path, before, after);
    return guardfiles_kit_judge(text, &change, 1);
}

static void t_the_list_before_the_change_counts(ctest_t *test) {
    const char *before = "a/file\tlines_open\n";
    const char *after = "# nothing\n";
    const guardfiles_change both[] = {guardfiles_kit_change("a/file", "one\n", "one\ntwo\n"),
                                      guardfiles_kit_change(GUARDFILES_KIT_LIST, before, after)};
    CHECK_EQ_U64(test, guardfiles_kit_judge(before, both, 2), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, guardfiles_kit_answers[0], GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, guardfiles_kit_judge(after, both, 2), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, guardfiles_kit_answers[0], GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, guardfiles_kit_judge(after, both, 1), GUARDFILES_NOT_PROTECTED);
}

static void t_the_list_itself_is_always_protected(ctest_t *test) {
    const char *longer = "a\tsealed\nb\tsealed\n";
    CHECK_EQ_U64(test, one("a\tsealed\n", GUARDFILES_KIT_LIST, "a\tsealed\n", longer), GUARDFILES_STRICTER);
    CHECK_EQ_U64(test, one("a\tsealed\n", GUARDFILES_KIT_LIST, longer, "a\tsealed\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tsealed\n", GUARDFILES_KIT_LIST, "a\tsealed\n", "a\tlines_open\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tsealed\n", GUARDFILES_KIT_LIST, "a\tsealed\n", NULL), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one(longer, GUARDFILES_KIT_LIST, longer, "b\tsealed\na\tsealed\n"), GUARDFILES_EQUAL);
}

static void t_lines_that_cover_the_list_judge_it_too(ctest_t *test) {
    const char *seal = "tools/guard\tsealed\n";
    const char *judge = "tools/guard/\tjudge\n";
    const char *open = GUARDFILES_KIT_LIST "\tlines_open\n";
    CHECK_EQ_U64(test, one(seal, GUARDFILES_KIT_LIST, seal, "tools/guard\tsealed\nb\tsealed\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(seal, GUARDFILES_KIT_LIST, seal, NULL), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one(judge, GUARDFILES_KIT_LIST, judge, "tools/guard/\tjudge\nb\tsealed\n"), GUARDFILES_JUDGE);
    CHECK_EQ_U64(test, one(judge, GUARDFILES_KIT_LIST, judge, NULL), GUARDFILES_JUDGE);
    CHECK_EQ_U64(test, one(open, GUARDFILES_KIT_LIST, open, GUARDFILES_KIT_LIST "\tlines_open\nb\tsealed\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one(open, GUARDFILES_KIT_LIST, open, "# nothing\n"), GUARDFILES_LOOSER);
}

static void t_a_new_list_leaves_nothing_known(ctest_t *test) {
    const char *born = "a\tlines_shut\n";
    const guardfiles_change both[] = {guardfiles_kit_change("a", "x\n", "x\ny\n"), guardfiles_kit_change(GUARDFILES_KIT_LIST, NULL, born)};
    CHECK_EQ_U64(test, guardfiles_kit_judge(NULL, both, 2), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_answers[0], GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_answers[1], GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_judge(born, both, 2), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_answers[0], GUARDFILES_NOT_KNOWN);
}

static void t_without_a_list_nothing_is_known(ctest_t *test) {
    CHECK_EQ_U64(test, one(NULL, "a", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_judge(NULL, NULL, 0), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_judge("", NULL, 0), GUARDFILES_NOT_PROTECTED);
    CHECK_EQ_U64(test, one(NULL, GUARDFILES_KIT_LIST, NULL, NULL), GUARDFILES_NOT_KNOWN);
}

static void t_a_list_it_cannot_read_leaves_nothing_known(ctest_t *test) {
    static const char *const bad[] = {
        "a\n", "a\t\n", "a\topen\n", "a\tlines_open", "\tsealed\n", "/a\tsealed\n", "a//b\tsealed\n", "./a\tsealed\n", "a/../b\tsealed\n",
        "a\tsealed words=1\n", "a\twatched words=1\n", "a\tjudge x\n", "a\tnumbers_max numbers=1\n", "a\tlines_shut numbers=1\n", "a\tlines_open columns=1\n",
        "a\tlines_open numbers=\n", "a\tlines_open numbers=0\n", "a\tlines_open numbers=33\n", "a\tlines_open numbers=1,1\n",
        "a\tlines_open numbers=1 numbers=2\n", "a\tlines_open words=1 words=2\n", "a\tlines_open words=1,2\n",
        "a\tlines_open words=1 numbers=1\n", "a\ttoml_lists x\n", "a\ttoml_lists x=wide\n", "a\ttoml_lists =open\n",
        "a\ttoml_lists t.=open\n", "a\ttoml_lists t.x=open t.x=shut\n", "a\ttoml_lists \"x\"=open\n", "a\ttoml_lists t*=open\n",
        "a\ttoml_lists \"t\".x=open\n", "a\tsealed\001\n"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_U64(test, one(bad[index], "other", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
        CHECK_EQ_U64(test, guardfiles_kit_answers[0], GUARDFILES_NOT_KNOWN);
    }
    CHECK_EQ_U64(test, one("a\tlines_open numbers=1,32\twords=2\n", "other", "x\n", "x\n"), GUARDFILES_NOT_PROTECTED);
}

static void t_a_list_holds_256_lines(ctest_t *test) {
    static char text[LONG_LIST];
    core_buf_t lines;
    (void)core_buf_init(&lines, text, sizeof text);
    core_buf_put_str(&lines, core_str_from_cstr("# a comment is no line\n"));
    for (uint64_t index = 0; index < GUARDFILES_LIST_LINES; index++) {
        core_buf_put_char(&lines, 'p');
        core_buf_put_u64(&lines, index);
        core_buf_put_str(&lines, core_str_from_cstr("\tsealed\n"));
    }
    CHECK_EQ_U64(test, one(core_buf_cstr(&lines), "p255", "x\n", "y\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(core_buf_cstr(&lines), "other", "x\n", "y\n"), GUARDFILES_NOT_PROTECTED);
    core_buf_put_str(&lines, core_str_from_cstr("one/more\tsealed\n"));
    CHECK_EQ_U64(test, one(core_buf_cstr(&lines), "other", "x\n", "y\n"), GUARDFILES_NOT_KNOWN);
}

static void t_a_folder_covers_whole_names_only(ctest_t *test) {
    CHECK_EQ_U64(test, one(list, "ci/run.sh", "x\n", "y\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(list, "ci/deep/run.sh", "x\n", "y\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(list, "ci", "x\n", "y\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(list, "circle", "x\n", "y\n"), GUARDFILES_NOT_PROTECTED);
    CHECK_EQ_U64(test, one(list, "c", "x\n", "y\n"), GUARDFILES_NOT_PROTECTED);
    CHECK_EQ_U64(test, one(list, "deep/ci/run.sh", "x\n", "y\n"), GUARDFILES_NOT_PROTECTED);
}

static void t_all_lines_that_cover_a_file_judge_it(ctest_t *test) {
    CHECK_EQ_U64(test, one(list, "limits/open.tsv", "x\n", "x\ny\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one(list, "limits/open.tsv", "x\ny\n", "x\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one(list, "limits/open.tsv", "x\ny\n", "y\nx\n"), GUARDFILES_EQUAL);
    CHECK_EQ_U64(test, one("a\tsealed\na\tlines_open\n", "a", "x\ny\n", "x\n"), GUARDFILES_NOT_KNOWN);
}

static void t_a_path_that_is_not_clean_is_not_known(ctest_t *test) {
    CHECK_EQ_U64(test, one(list, "ci//run.sh", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(list, "./other", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(list, "other/../ci/run.sh", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(list, "/other", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(list, "", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
}

static void t_a_deleted_file_is_looser(ctest_t *test) {
    CHECK_EQ_U64(test, one("a\tlines_open\n", "a", "x\n", NULL), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tlines_shut\n", "a", "", NULL), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tsealed\n", "a", "half", NULL), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\ttoml_lists x=free\n", "a", "x = 1\n", NULL), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tlines_open\n", "a", NULL, NULL), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one("a\tlines_open\n", "b", "x\n", NULL), GUARDFILES_NOT_PROTECTED);
}

static void t_a_renamed_file_is_looser(ctest_t *test) {
    const guardfiles_change both[] = {guardfiles_kit_change("a", "x\n", NULL), guardfiles_kit_change("b", NULL, "x\n")};
    CHECK_EQ_U64(test, guardfiles_kit_judge("a\tlines_open\n", both, 2), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, guardfiles_kit_answers[1], GUARDFILES_NOT_PROTECTED);
}

static void t_a_new_file_is_compared_with_an_empty_one(ctest_t *test) {
    CHECK_EQ_U64(test, one("a\tlines_open\n", "a/new", NULL, "x\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tlines_shut\n", "a/new", NULL, "x\n"), GUARDFILES_STRICTER);
    CHECK_EQ_U64(test, one("a\tnumbers_max\n", "a/new", NULL, "x = 1\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one("a\tlines_open\n", "a/new", NULL, "# x\n"), GUARDFILES_EQUAL);
}

static void t_the_judge_and_a_sealed_file_are_not_compared(ctest_t *test) {
    CHECK_EQ_U64(test, one(list, "gate/pin", "x\n", "y\n"), GUARDFILES_JUDGE);
    CHECK_EQ_U64(test, one(list, "gate/pin", "x\n", NULL), GUARDFILES_JUDGE);
    CHECK_EQ_U64(test, one(list, "ci/run.sh", "x\n", "x\n"), GUARDFILES_NOT_KNOWN);
}

static void t_a_watched_text_asks_a_second_reader_whatever_changes(ctest_t *test) {
    static const char watch[] = "a\twatched\n";
    static const char *const versions[] = {"x\n", "", "x\ny\n", "9 9\n"};
    for (size_t before = 0; before < sizeof versions / sizeof versions[0]; before++) {
        for (size_t after = 0; after < sizeof versions / sizeof versions[0]; after++) {
            CHECK_EQ_U64(test, one(watch, "a/b", versions[before], versions[after]), GUARDFILES_STRICTER);
        }
        CHECK_EQ_U64(test, one(watch, "a/b", NULL, versions[before]), GUARDFILES_STRICTER);
        CHECK_EQ_U64(test, one(watch, "a/b", versions[before], NULL), GUARDFILES_LOOSER);
    }
    CHECK_EQ_U64(test, one(watch, "a/b", "x\n", "\001"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(watch, "a/b", "\001", "x\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(watch, "a/b", NULL, "\001"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(watch, "a/b", "x\n", "half"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one(watch, "b", "x\n", "y\n"), GUARDFILES_NOT_PROTECTED);
}

static void t_watched_never_takes_an_answer_away(ctest_t *test) {
    CHECK_EQ_U64(test, one("a\twatched\na\tsealed\n", "a", "x\n", "y\n"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, one("a\tlines_shut\na\twatched\n", "a", "x\ny\n", "x\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tjudge\na\twatched\n", "a", "x\n", "y\n"), GUARDFILES_JUDGE);
    CHECK_EQ_U64(test, one("a\tsealed\n", GUARDFILES_KIT_LIST, "a\tsealed\n", "a\twatched\n"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, one("a\tsealed\n", GUARDFILES_KIT_LIST, "a\tsealed\n", "a\tsealed\na\twatched\n"), GUARDFILES_STRICTER);
}

static void t_the_worst_answer_over_all_files_counts(ctest_t *test) {
    const guardfiles_change changes[] = {
        guardfiles_kit_change("other", "x\n", "y\n"),    guardfiles_kit_change("limits/b", "x\n", "# c\nx\n"),
        guardfiles_kit_change("limits/a", "", "x\n"),    guardfiles_kit_change("limits/c", "x\n", ""),
        guardfiles_kit_change("ci/run.sh", "x\n", "y\n"), guardfiles_kit_change("gate/pin", "x\n", "y\n")};
    for (uint32_t count = 0; count <= sizeof changes / sizeof changes[0]; count++) {
        guardfiles_answer worst = guardfiles_kit_judge(list, changes, count);
        CHECK_EQ_U64(test, worst, count == 0 ? 0 : count - 1);
        for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, guardfiles_kit_answers[index], index);
    }
}

static void t_a_better_answer_after_a_worse_one_changes_nothing(ctest_t *test) {
    const guardfiles_change changes[] = {guardfiles_kit_change("limits/c", "x\n", ""), guardfiles_kit_change("limits/a", "", "x\n"),
                                         guardfiles_kit_change("other", "x\n", "y\n")};
    CHECK_EQ_U64(test, guardfiles_kit_judge(list, changes, 3), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, guardfiles_kit_answers[1], GUARDFILES_STRICTER);
}

static void t_looser_and_not_known_ask_for_the_owner(ctest_t *test) {
    CHECK_EQ_U64(test, guardfiles_asks(GUARDFILES_NOT_PROTECTED), GUARDFILES_ASK_NOBODY);
    CHECK_EQ_U64(test, guardfiles_asks(GUARDFILES_EQUAL), GUARDFILES_ASK_TWO_READERS);
    CHECK_EQ_U64(test, guardfiles_asks(GUARDFILES_STRICTER), GUARDFILES_ASK_TWO_READERS);
    CHECK_EQ_U64(test, guardfiles_asks(GUARDFILES_LOOSER), GUARDFILES_ASK_OWNER);
    CHECK_EQ_U64(test, guardfiles_asks(GUARDFILES_NOT_KNOWN), GUARDFILES_ASK_OWNER);
    CHECK_EQ_U64(test, guardfiles_asks(GUARDFILES_JUDGE), GUARDFILES_ASK_JUDGECHANGE);
}

CTEST_SUITE("guardfiles_list",
            {"the_list_before_the_change_counts", t_the_list_before_the_change_counts},
            {"the_list_itself_is_always_protected", t_the_list_itself_is_always_protected},
            {"lines_that_cover_the_list_judge_it_too", t_lines_that_cover_the_list_judge_it_too},
            {"a_new_list_leaves_nothing_known", t_a_new_list_leaves_nothing_known},
            {"without_a_list_nothing_is_known", t_without_a_list_nothing_is_known},
            {"a_list_it_cannot_read_leaves_nothing_known", t_a_list_it_cannot_read_leaves_nothing_known},
            {"a_list_holds_256_lines", t_a_list_holds_256_lines},
            {"a_folder_covers_whole_names_only", t_a_folder_covers_whole_names_only},
            {"all_lines_that_cover_a_file_judge_it", t_all_lines_that_cover_a_file_judge_it},
            {"a_path_that_is_not_clean_is_not_known", t_a_path_that_is_not_clean_is_not_known},
            {"a_deleted_file_is_looser", t_a_deleted_file_is_looser},
            {"a_renamed_file_is_looser", t_a_renamed_file_is_looser},
            {"a_new_file_is_compared_with_an_empty_one", t_a_new_file_is_compared_with_an_empty_one},
            {"the_judge_and_a_sealed_file_are_not_compared", t_the_judge_and_a_sealed_file_are_not_compared},
            {"a_watched_text_asks_a_second_reader_whatever_changes", t_a_watched_text_asks_a_second_reader_whatever_changes},
            {"watched_never_takes_an_answer_away", t_watched_never_takes_an_answer_away},
            {"the_worst_answer_over_all_files_counts", t_the_worst_answer_over_all_files_counts},
            {"a_better_answer_after_a_worse_one_changes_nothing", t_a_better_answer_after_a_worse_one_changes_nothing},
            {"looser_and_not_known_ask_for_the_owner", t_looser_and_not_known_ask_for_the_owner})
