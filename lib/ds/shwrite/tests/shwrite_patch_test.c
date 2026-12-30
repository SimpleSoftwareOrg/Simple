#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shwrite/tests/shwrite_git.h"
#include "lib/ds/shwrite/tests/shwrite_kit.h"

static bool in_after(const shwrite_git_row *row, core_str_t path) {
    for (size_t index = 0; index < 4 && row->after[index].path != NULL; index++) {
        if (core_str_eq(path, core_str_from_cstr(row->after[index].path))) return true;
    }
    return false;
}

static void check_git_files(ctest_t *test, const shwrite_git_row *row) {
    for (size_t index = 0; index < 4 && row->after[index].path != NULL; index++) {
        core_str_t text = {0};
        treerows_mode mode = TREEROWS_PLAIN;
        CHECK(test, shwrite_kit_after(row->after[index].path, &text, &mode));
        CHECK(test, core_str_eq(text, core_str_from_cstr(row->after[index].text)));
        CHECK_EQ_U64(test, mode, row->after[index].mode);
    }
}

static void check_git_removed(ctest_t *test, const shwrite_git_row *row) {
    for (size_t index = 0; index < 4 && row->before[index].path != NULL; index++) {
        core_str_t text = {0};
        treerows_mode mode = TREEROWS_PLAIN;
        if (!in_after(row, core_str_from_cstr(row->before[index].path))) {
            CHECK(test, !shwrite_kit_after(row->before[index].path, &text, &mode));
        }
    }
}

static void check_git_after(ctest_t *test, const shwrite_git_row *row, const shwrite_kit_state *state) {
    check_git_files(test, row);
    check_git_removed(test, row);
    for (size_t index = 0; index < state->list->count; index++) {
        const shwrite_change *change = &state->list->changes[index];
        if (change->kind == SHWRITE_FILE) CHECK(test, in_after(row, change->path));
    }
}

static void check_git_row(ctest_t *test, const shwrite_git_row *row) {
    shwrite_kit_open();
    for (size_t index = 0; index < 4 && row->before[index].path != NULL; index++) {
        CHECK(test, shwrite_kit_set(row->before[index].path, row->before[index].mode, row->before[index].text));
    }
    const shwrite_kit_state *state = shwrite_kit_ask("patch", row->patch);
    CHECK_EQ_STR(test, state->answer == SHWRITE_DONE ? row->name : state->said.text, row->name);
    CHECK(test, state->sound);
    check_git_after(test, row, state);
}

static void t_a_patch_from_git_is_applied(ctest_t *test) {
    CHECK(test, shwrite_git_row_count == 28);
    for (size_t index = 0; index < shwrite_git_row_count; index++) {
        check_git_row(test, &shwrite_git_rows[index]);
    }
}

static char g_big[SHWRITE_INPUT - 7];
static char g_many_lines[SHWRITE_SHIFT + 8];

static void check_shift(ctest_t *test, const char *patch, bool done, const char *expected) {
    const shwrite_kit_state *state = shwrite_kit_ask("patch", patch);
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, done ? SHWRITE_DONE : SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, expected) != NULL);
}

static void t_a_hunk_moves_to_the_one_place_that_fits(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    check_shift(test, "--- a/rows\n+++ b/rows\n@@ -9,3 +9,3 @@\n row 9\n-row 10\n+ten\n row 11\n", true, "1 file, 1 hunk\n");
    check_shift(test, "--- a/rows\n+++ b/rows\n@@ -5,3 +5,3 @@\n row 9\n-row 10\n+ten\n row 11\n", true, "1 moved\n");
    check_shift(test, "--- a/rows\n+++ b/rows\n@@ -40,3 +40,3 @@\n row 9\n-row 10\n+ten\n row 11\n", true, "1 moved\n");
    check_shift(test, "--- a/rows\n+++ b/rows\n@@ -209,3 +209,3 @@\n row 9\n-row 10\n+ten\n row 11\n", true, "1 moved\n");
    check_shift(test, "--- a/rows\n+++ b/rows\n@@ -210,3 +210,3 @@\n row 9\n-row 10\n+ten\n row 11\n", false,
                "does not fit near line 210; it stands at line 9");
    memset(g_many_lines, '\n', SHWRITE_SHIFT + 1u);
    memcpy(g_many_lines + SHWRITE_SHIFT, "x\n", 3);
    CHECK(test, shwrite_kit_set("far", TREEROWS_PLAIN, g_many_lines));
    check_shift(test, "--- a/far\n+++ b/far\n@@ -1 +1 @@\n-x\n+y\n", true, "1 moved\n");
    memcpy(g_many_lines + SHWRITE_SHIFT, "\nx\n", 4);
    CHECK(test, shwrite_kit_set("far", TREEROWS_PLAIN, g_many_lines));
    check_shift(test, "--- a/far\n+++ b/far\n@@ -1 +1 @@\n-x\n+y\n", false, "it stands at line 202");
}

static void check_dup_patch(ctest_t *test, const char *patch, const char *expected) {
    const shwrite_kit_state *state = shwrite_kit_ask("patch", patch);
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, SHWRITE_DONE);
    CHECK(test, core_str_eq(shwrite_kit_find("dup")->content, core_str_from_cstr(expected)));
}

static void t_two_places_are_refused(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("dup", TREEROWS_PLAIN, "a\nb\nc\nx\nx\nx\nx\nx\na\nb\nc\n"));
    check_dup_patch(test, "--- a/dup\n+++ b/dup\n@@ -1,3 +1,3 @@\n a\n-b\n+B\n c\n", "a\nB\nc\nx\nx\nx\nx\nx\na\nb\nc\n");
    check_dup_patch(test, "--- a/dup\n+++ b/dup\n@@ -9,3 +1,3 @@\n a\n-b\n+B\n c\n", "a\nb\nc\nx\nx\nx\nx\nx\na\nB\nc\n");
    const shwrite_kit_state *state = shwrite_kit_ask("patch", "--- a/dup\n+++ b/dup\n@@ -4,3 +1,3 @@\n a\n-b\n+B\n c\n");
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, "fits at lines 1 and 9") != NULL);
}

static void t_the_next_hunk_moves_along(ctest_t *test) {
    static const char shifted_rows[] =
        "front\n"
        "row 1\nrow 2\nrow 3\nrow 4\nrow 5\nrow 6\nrow 7\nrow 8\nrow 9\nrow 10\n"
        "row 11\nrow 12\nrow 13\nrow 14\nrow 15\nrow 16\nrow 17\nrow 18\nrow 19\nrow 20\n"
        "row 21\nrow 22\nrow 23\nrow 24\nrow 25\nrow 26\nrow 27\nrow 28\nrow 29\nrow 30\n"
        "row 31\nrow 32\nrow 33\nrow 34\nrow 35\nrow 36\nrow 37\nrow 38\nrow 39\nrow 40\n";
    static const char patch[] =
        "--- a/rows\n+++ b/rows\n"
        "@@ -1,6 +1,7 @@\n row 1\n row 2\n-row 3\n+three\n+and\n row 4\n row 5\n row 6\n"
        "@@ -27,7 +28,6 @@\n row 27\n row 28\n row 29\n-row 30\n row 31\n row 32\n row 33\n";
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("rows", TREEROWS_PLAIN, shifted_rows));
    const shwrite_kit_state *state = shwrite_kit_ask("patch", patch);
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_STR(test, state->said.text, "patch: 1 file, 2 hunks, 1 moved\n");
}

static void t_the_line_that_differs_is_named(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("patch", "--- a/rows\n+++ b/rows\n@@ -9,3 +9,3 @@\n row 9\n-row  10\n+ten\n row 11\n");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, "from line 9 on 1 line is the same, then line 10 has: row 10") != NULL);
}

static void t_wrong_counts_are_refused(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("patch", "--- a/rows\n+++ b/rows\n@@ -1,1 +1,2 @@\n row 1\n+new\n+more\n");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_STR(test, state->said.text, "patch: line 6 of the patch belongs to no hunk; correct the @@ line in front of it\n");
    state = shwrite_kit_ask("patch", "--- a/rows\n+++ b/rows\n@@ -1,3 +1,4 @@\n row 1\n+new\n row 2\n");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, "the counts of the hunk at line 3 of the patch are wrong") != NULL);
}

static void t_the_hint_is_right_when_the_room_is_full(ctest_t *test) {
    static const char patch[] =
        "--- a/big\n+++ b/big\n@@ -1 +1 @@\n-a\n+b\n"
        "--- a/a.txt\n+++ b/a.txt\n@@ -1,3 +1,3 @@\n one\n two\n-NOPE\n+Y\n";
    memset(g_big, 'x', sizeof g_big - 1u);
    memcpy(g_big, "a\n", 2);
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("big", TREEROWS_PLAIN, g_big));
    const shwrite_kit_state *state = shwrite_kit_ask("patch", patch);
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_STR(test, state->said.text,
                 "patch: a.txt: hunk 1 (line 8 of the patch) does not fit near line 1; "
                 "from line 1 on 2 lines are the same, then line 3 has: three\n");
}

static void check_lost(ctest_t *test, const char *patch, const char *line_word) {
    const shwrite_kit_state *state = shwrite_kit_ask("patch", patch);
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, line_word) != NULL);
    CHECK(test, strstr(state->said.text, "belongs to no hunk") != NULL);
}

static void t_no_change_is_lost(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("x", TREEROWS_PLAIN, "a\n-- old\n- \nd\n"));
    check_lost(test, "--- a/x\n+++ b/x\n@@ -1,1 +1,2 @@\n a\n+b\n--- old\n", "line 6 ");
    check_lost(test, "--- a/x\n+++ b/x\n@@ -1,1 +1,2 @@\n a\n+b\n\n+c\n", "line 7 ");
    check_lost(test, "--- a/x\n+++ b/x\n@@ -1,1 +1,2 @@\n a\n+b\n-- \n+c\n", "line 6 ");
    check_lost(test, "--- a/x\n+++ b/x\n@@ -1,1 +1,2 @@\n a\n+b\n-- \n", "line 6 ");
    check_lost(test, "--- a/x\n+++ b/x\n@@ -1,1 +1,2 @@\n a\n+b\n-- \ndiff --git a/y b/y\n", "line 6 ");
    check_lost(test, "--- a/x\n+++ b/x\n@@ -1,1 +1,2 @@\n a\n+b\nnew mode 100755\n", "line 6 ");
    check_lost(test, "--- a/x\n+++ b/x\n-a\n+b\n", "line 3 ");
}

static void t_a_section_without_a_hunk_is_refused(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("x", TREEROWS_PLAIN, "a\n"));
    const shwrite_kit_state *state = shwrite_kit_ask("patch", "--- a/x\n+++ b/x\n");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, "section at line 1") != NULL);
    state = shwrite_kit_ask("patch", "diff --git a/x b/x\nindex 1..2 100644\n");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, "section at line 1") != NULL);
    check_lost(test, "@@ -1 +1 @@\n-a\n+b\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-a\n+b\n", "line 1 ");
}

static void t_an_empty_line_between_hunks(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("abc", TREEROWS_PLAIN, "a\nb\nc\n"));
    const shwrite_kit_state *state = shwrite_kit_ask("patch", "--- a/abc\n+++ b/abc\n@@ -1 +1 @@\n-a\n+A\n\n@@ -3 +3 @@\n-c\n+C\n");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK(test, core_str_eq(shwrite_kit_find("abc")->content, core_str_from_cstr("A\nb\nC\n")));
    CHECK_EQ_STR(test, state->said.text, "patch: 1 file, 2 hunks\n");
}

static void t_one_bad_hunk_changes_nothing(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    static const char patch[] =
        "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n"
        "--- a/lib/deep/two.c\n+++ b/lib/deep/two.c\n@@ -1 +1 @@\n-NOPE\n+two\n";
    const shwrite_kit_state *state = shwrite_kit_ask("patch", patch);
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_U64(test, state->list->count, 0);
}

static void check_empty_patch_names(ctest_t *test) {
    static const char *const empty_cases[][2] = {
        {"\n--- /dev/null\n+++ /dev/null\n@@ -0,0 +0,0 @@\n",
         "patch: the section at line 2 of the patch names no file; write its path in the lines --- and +++\n"},
        {"diff --git a/ b/\nnew file mode 100644\n",
         "patch: the section at line 1 of the patch names no file; write its path in the lines --- and +++\n"},
        {"--- a/.\n+++ /dev/null\n@@ -0,0 +0,0 @@\n", "patch: \".\" is no path\n"},
        {"--- /dev/null\n+++ b/.\n@@ -0,0 +0,0 @@\n", "patch: \".\" is no path\n"},
        {"diff --git a/x b/y\nrename from \nrename to y\n",
         "patch: the section at line 1 of the patch needs two lines for a rename or copy, from and to, each with a path\n"},
        {"diff --git a/empty b/\nrename from empty\nrename to \n",
         "patch: the section at line 1 of the patch needs two lines for a rename or copy, from and to, each with a path\n"},
        {"diff --git a/x b/y\ncopy from \ncopy to y\n",
         "patch: the section at line 1 of the patch needs two lines for a rename or copy, from and to, each with a path\n"},
        {"diff --git a/empty b/.\nrename from empty\nrename to .\n", "patch: \".\" is no path\n"},
        {"diff --git a/. b/y\nrename from .\nrename to y\n", "patch: \".\" is no path\n"},
        {"diff --git a/missing b/missing\ndeleted file mode 100644\n--- /dev/null\n+++ b/missing\n@@ -0,0 +0,0 @@\n",
         "patch: the section at line 1 of the patch names no file; write its path in the lines --- and +++\n"},
    };
    CHECK(test, shwrite_kit_set("empty", TREEROWS_PLAIN, ""));
    for (size_t index = 0; index < sizeof empty_cases / sizeof empty_cases[0]; index++) {
        const shwrite_kit_state *state = shwrite_kit_ask("patch", empty_cases[index][0]);
        CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
        CHECK_EQ_U64(test, state->said.exit_code, 1);
        CHECK_EQ_STR(test, state->said.text, empty_cases[index][1]);
    }
}

static void check_hidden_patch(ctest_t *test) {
    shwrite_kit_hide_contents();
    const shwrite_kit_state *hidden = shwrite_kit_ask("patch", "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+two\n");
    CHECK(test, hidden->sound && hidden->answer == SHWRITE_REFUSED);
    CHECK_EQ_U64(test, hidden->said.exit_code, 1);
    CHECK_EQ_STR(test, hidden->said.text, "patch: a.txt: the content of this file is not here; give the whole file with write\n");
}

static void t_half_a_rename_is_refused(ctest_t *test) {
    static const char *const cases[][2] = {
        {"diff --git a/a.txt b/a.txt\nrename to b.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n",
         "patch: the section at line 1 of the patch needs two lines for a rename or copy, from and to, each with a path\n"},
        {"diff --git a/a.txt b/a.txt\ncopy to b.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n",
         "patch: the section at line 1 of the patch needs two lines for a rename or copy, from and to, each with a path\n"},
        {"diff --git a/a.txt b/b.txt\ncopy from a.txt\n",
         "patch: the section at line 1 of the patch needs two lines for a rename or copy, from and to, each with a path\n"},
        {"diff --git a/a.txt b/b.txt\nrename from a.txt\ncopy to b.txt\n",
         "patch: line 3 of the patch names a second kind of change; one of new, deleted, rename and copy\n"},
        {"diff --git a/a.txt b/b.txt\nnew file mode 100644\nrename from a.txt\nrename to b.txt\n",
         "patch: line 3 of the patch names a second kind of change; one of new, deleted, rename and copy\n"},
    };
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const shwrite_kit_state *state = shwrite_kit_ask("patch", cases[index][0]);
        CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
        CHECK_EQ_STR(test, state->said.text, cases[index][1]);
    }
}

static void t_a_refusal_names_the_line_in_the_second_section(ctest_t *test) {
    static const char *const cases[][2] = {
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\n--- a/lib/one.c\n+++ b/lib/one.c\n@@ int one @@\n-int one;\n+x\n",
         "patch: line 8 of the patch is no hunk head; write @@ -LINE,COUNT +LINE,COUNT @@\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\n--- a/lib/one.c\n+++ b/lib/one.c\n\n@@\n-int one;\n+x\n",
         "patch: line 9 of the patch is no hunk head; write @@ -LINE,COUNT +LINE,COUNT @@\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\ndiff --git a/l b/l\nnew file mode 120000\n--- /dev/null\n+++ b/l\n@@ -0,0 +1 @@\n+lib\n",
         "patch: line 7 of the patch has a file mode that is not 100644 or 100755; leave this file out\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\ndiff --git a/p.png b/p.png\nindex 1..2 100644\nBinary files a/p.png and b/p.png differ\n",
         "patch: line 8 of the patch is a binary change; leave this file out\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\ndiff --git a/p.png b/p.png\nGIT binary patch\nliteral 0\n",
         "patch: line 7 of the patch is a binary change; leave this file out\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\ndiff --git a/lib/one.c b/one.c\nold mode 100644\nnew mode 100755\n",
         "patch: line 6 of the patch does not name one file; write diff --git a/PATH b/PATH, and for a rename the lines rename from and rename to\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\ndiff --git x\nnew mode 100755\n",
         "patch: line 6 of the patch does not name one file; write diff --git a/PATH b/PATH, and for a rename the lines rename from and rename to\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\ndiff --git a/run.sh b/go.sh\nrename from run.sh\n",
         "patch: the section at line 6 of the patch needs two lines for a rename or copy, from and to, each with a path\n"},
        {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\n--- /dev/null\n+++ /dev/null\n@@ -0,0 +0,0 @@\n",
         "patch: the section at line 6 of the patch names no file; write its path in the lines --- and +++\n"},
    };
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const shwrite_kit_state *state = shwrite_kit_ask("patch", cases[index][0]);
        CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
        CHECK_EQ_STR(test, state->said.text, cases[index][1]);
    }
}

static void t_an_old_line_without_its_end_is_the_last(ctest_t *test) {
    static const char bare[] = "--- a/f\n+++ b/f\n@@ -1,2 +1,2 @@\n one\n-two\n\\ No newline at end of file\n+three\n";
    static const char *const others[] = {"one\ntwo\nthree\n", "one\ntwo_extra\n", "one\ntwo\n"};
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, shwrite_kit_set("f", TREEROWS_PLAIN, others[index]));
        const shwrite_kit_state *state = shwrite_kit_ask("patch", bare);
        CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
        CHECK(test, strstr(state->said.text, "does not fit near line 1; ") != NULL);
    }
    CHECK(test, shwrite_kit_set("f", TREEROWS_PLAIN, "one\ntwo"));
    CHECK_EQ_STR(test, shwrite_kit_ask("patch", bare)->said.text, "patch: 1 file, 1 hunk\n");
    CHECK(test, core_str_eq(shwrite_kit_find("f")->content, core_str_from_cstr("one\nthree\n")));
    CHECK_EQ_U64(test, shwrite_kit_ask("patch", "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\n")->answer, SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_ask("patch", "--- a/a.txt\n+++ b/a.txt\n@@ -1 +0,0 @@\n-one")->answer, SHWRITE_REFUSED);
}

static void t_a_patch_of_more_than_one_mebibyte(ctest_t *test) {
    memset(g_big, '\n', SHWRITE_PATCH + 1u);
    memcpy(g_big, "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\n", 44);
    CHECK(test, shwrite_kit_usual());
    CHECK_EQ_STR(test, shwrite_kit_ask_str("patch", (core_str_t){g_big, SHWRITE_PATCH})->said.text, "patch: 1 file, 1 hunk\n");
    const shwrite_kit_state *state = shwrite_kit_ask_str("patch", (core_str_t){g_big, SHWRITE_PATCH + 1});
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_STR(test, state->said.text, "patch: patch is larger than 1 MiB\n");
}

static void t_strange_patches_are_refused(ctest_t *test) {
    static const char *const cases[] = {
        "diff --git a/x b/x\nBinary files a/x and b/x differ\n",
        "diff --git a/x b/x\nnew file mode 120000\n",
        "--- /dev/null\n+++ b/a.txt\n@@ -0,0 +1 @@\n+x\n",
        "diff --git a/a.txt b/z\nrename from a.txt\n",
        "--- /dev/null\n+++ \"b/\\320\\266.txt\"\n@@ -0,0 +1 @@\n+a\n",
        "diff --git \"a/\\320\" \"b/\\320\"\nnew file mode 100644\n",
        "diff --git a/a.txt b/z\nrename from a.txt\nrename to \"\\320\"\n",
        "--- a/a.txt\n+++ /dev/null\n@@ -1 +0,0 @@\n-one\n",
        "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\n\\ No newline at end of file\n",
        "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+x\n--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+y\n",
        "just text\n",
    };
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_U64(test, shwrite_kit_ask("patch", cases[index])->answer, SHWRITE_REFUSED);
    }
    const shwrite_kit_state *state = shwrite_kit_ask("patch", "--- a/x.orig\n+++ b/x\n@@ -1 +1 @@\n-a\n+b\n");
    CHECK_EQ_STR(test, state->said.text, "patch: x.orig and x: two names without a rename\n");
    state = shwrite_kit_ask("patch", "diff --git a/a.txt b/run.sh\nrename from a.txt\nrename to run.sh\n");
    CHECK_EQ_STR(test, state->said.text, "patch: run.sh: is there already\n");
    state = shwrite_kit_ask("patch", "diff --git a/a.txt b/run.sh\ncopy from a.txt\ncopy to run.sh\n");
    CHECK_EQ_STR(test, state->said.text, "patch: run.sh: is there already\n");
    CHECK_EQ_U64(test, shwrite_kit_ask("patch|-p2", "")->answer, SHWRITE_REFUSED);
    check_empty_patch_names(test);
    check_hidden_patch(test);
}

static void t_mail_around_a_patch_is_skipped(ctest_t *test) {
    static const char mail[] =
        "text\n---\n x | 1 +\n\n"
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n-- \n2.53.0\n\n"
        "Subject: two\n\n- item\n---\n"
        "diff --git a/y b/y\nnew file mode 100644\n--- /dev/null\n+++ b/y\n@@ -0,0 +1 @@\n+y\n-- \n2.53.0\n";
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("patch", mail);
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_STR(test, state->said.text, "patch: 2 files, 2 hunks\n");
}

static void t_p1_and_p0(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("lib/a", TREEROWS_PLAIN, "one\n"));
    CHECK(test, shwrite_kit_ask("patch|-p1", "--- x/lib/a\n+++ y/lib/a\n@@ -1 +1 @@\n-one\n+two\n")->answer == SHWRITE_DONE);
    CHECK(test, shwrite_kit_ask("patch|-p0", "--- lib/a\n+++ lib/a\n@@ -1 +1 @@\n-one\n+two\n")->answer == SHWRITE_DONE);
    CHECK(test, shwrite_kit_ask("patch", "--- lib/a\n+++ lib/a\n@@ -1 +1 @@\n-one\n+two\n")->answer == SHWRITE_DONE);
}

static void t_a_bare_empty_line_before_backslash_is_refused(ctest_t *test) {
    static const char *const cases[] = {
        "--- a/a.txt\n+++ b/a.txt\n@@ -1,1 +1,1 @@\n\n\\ No newline at end of file\n",
        "d\n--- a/a.txt\n+++ b/a.txt\n@@ -1,1 +1,1 @@\n\n\\\n",
        "--- a/b\n+++ b/b\n@@ -1,1 +1,1 @@\n\n\\ No newline at end of file\n",
        "--- a/single\n+++ b/single\n@@ -1,2 +1,1 @@\n\n\\ No newline at end of file\n-one\n",
        "--- a/a.txt\n+++ b/a.txt\n@@ -1,1 +1,1 @@\n-\n\\ No newline at end of file\n+x\n",
        "--- a/a.txt\n+++ b/a.txt\n@@ -1,1 +1,1 @@\n \n\\ No newline at end of file\n",
        "--- a/a.txt\n+++ b/a.txt\n@@ -3,1 +3,1 @@\n-three\n+\n\\ No newline at end of file\n",
    };
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("b", TREEROWS_PLAIN, ""));
    CHECK(test, shwrite_kit_set("single", TREEROWS_PLAIN, "one\n"));
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const shwrite_kit_state *state = shwrite_kit_ask("patch", cases[index]);
        CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
        CHECK_EQ_U64(test, state->said.exit_code, 1);
        CHECK(test, strstr(state->said.text, " of the patch has an empty line in front of \"\\ No newline at end of file\"") != NULL);
    }
}

static const char *const g_outside_cases[][2] = {
    {"Binary files a/A and b/A differ\n--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n",
     "patch: line 1 of the patch is a binary change; leave this file out\n"},
    {"Only in a: NAME\n--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n",
     "patch: line 1 of the patch says that a file is on one side only; use write or rm for this file and take the line out\n"},
    {"text\nBinary files 'a/A b' and 'b/A b' differ\ndiff -ru a/a.txt b/a.txt\n"
     "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n",
     "patch: line 2 of the patch is a binary change; leave this file out\n"},
    {"text\n\nOnly in 'a/s p': 'one side'\ndiff -ru a/a.txt b/a.txt\n"
     "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n",
     "patch: line 3 of the patch says that a file is on one side only; use write or rm for this file and take the line out\n"},
    {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\nOnly in b: new\ndiff -ru a/run.sh b/run.sh\n"
     "--- a/run.sh\n+++ b/run.sh\n@@ -1 +1 @@\n-go\n+GO\n",
     "patch: line 6 of the patch says that a file is on one side only; use write or rm for this file and take the line out\n"},
    {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\nOnly in b: new",
     "patch: line 6 of the patch says that a file is on one side only; use write or rm for this file and take the line out\n"},
    {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n-- \n2.53.0\nBinary files a/A and b/A differ\n",
     "patch: line 8 of the patch is a binary change; leave this file out\n"},
    {"Only in a: NAME\n",
     "patch: line 1 of the patch says that a file is on one side only; use write or rm for this file and take the line out\n"},
    {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\nBinary files are left out.\n",
     "patch: line 6 of the patch is a binary change; leave this file out\n"},
    {"--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n a.txt | 2 +-\n",
     "patch: line 6 of the patch belongs to no hunk; correct the @@ line in front of it\n"},
};

static void t_a_difference_outside_of_a_hunk_is_refused(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof g_outside_cases / sizeof g_outside_cases[0]; index++) {
        const shwrite_kit_state *state = shwrite_kit_ask("patch", g_outside_cases[index][0]);
        CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
        CHECK_EQ_U64(test, state->list->count, 0);
        CHECK_EQ_U64(test, state->said.exit_code, 1);
        CHECK_EQ_STR(test, state->said.text, g_outside_cases[index][1]);
    }
}

static void t_text_that_is_no_difference_stays_allowed(ctest_t *test) {
    static const char mail[] =
        "From 0123 Mon Sep 17 00:00:00 2001\n"
        "Subject: keep pictures\n\n"
        "Binary files are left out.\n"
        "Binary files here and there are large.\n"
        "Binary files and pictures differ\n"
        "Binary files: none\n"
        "Only in two places.\n"
        "Only in two cases:\n"
        "Only in: nothing\n"
        " Only in a: NAME\n"
        "---\n"
        "--- a/a.txt\n+++ b/a.txt\n@@ -1 +1 @@\n-one\n+ONE\n";
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("patch", mail);
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_STR(test, state->said.text, "patch: 1 file, 1 hunk\n");
    CHECK(test, core_str_eq(shwrite_kit_find("a.txt")->content, core_str_from_cstr("ONE\ntwo\nthree\n")));
}

CTEST_SUITE("shwrite_patch",
            {"a_patch_from_git_is_applied", t_a_patch_from_git_is_applied},
            {"a_hunk_moves_to_the_one_place_that_fits", t_a_hunk_moves_to_the_one_place_that_fits},
            {"two_places_are_refused", t_two_places_are_refused},
            {"the_next_hunk_moves_along", t_the_next_hunk_moves_along},
            {"the_line_that_differs_is_named", t_the_line_that_differs_is_named},
            {"the_hint_is_right_when_the_room_is_full", t_the_hint_is_right_when_the_room_is_full},
            {"wrong_counts_are_refused", t_wrong_counts_are_refused},
            {"no_change_is_lost", t_no_change_is_lost},
            {"a_section_without_a_hunk_is_refused", t_a_section_without_a_hunk_is_refused},
            {"an_empty_line_between_hunks", t_an_empty_line_between_hunks},
            {"one_bad_hunk_changes_nothing", t_one_bad_hunk_changes_nothing},
            {"half_a_rename_is_refused", t_half_a_rename_is_refused},
            {"a_refusal_names_the_line_in_the_second_section", t_a_refusal_names_the_line_in_the_second_section},
            {"an_old_line_without_its_end_is_the_last", t_an_old_line_without_its_end_is_the_last},
            {"a_patch_of_more_than_one_mebibyte", t_a_patch_of_more_than_one_mebibyte},
            {"strange_patches_are_refused", t_strange_patches_are_refused},
            {"mail_around_a_patch_is_skipped", t_mail_around_a_patch_is_skipped},
            {"p1_and_p0", t_p1_and_p0},
            {"a_bare_empty_line_before_backslash_is_refused", t_a_bare_empty_line_before_backslash_is_refused},
            {"a_difference_outside_of_a_hunk_is_refused", t_a_difference_outside_of_a_hunk_is_refused},
            {"text_that_is_no_difference_stays_allowed", t_text_that_is_no_difference_stays_allowed})
