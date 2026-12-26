#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/tests/diffrows_kit.h"

enum { ROOM = DIFFROWS_PATCH_BYTES + 2, RUN = 9, REFUSED = 13, REFUSED_LATER = 30 };

typedef struct refused_case {
    const char *patch;
    uint32_t line;
} refused_case;

static const char file_line[] = "diff --git a/one b/one\n";

static const refused_case refused[REFUSED] = {
    {"commit 1\n", 1},
    {"\n", 1},
    {"@@ -1 +1 @@\n-a\n+b\n", 1},
    {"diff --cc one\n", 1},
    {"diff --git a/one b/two\nindex 1..2\n", 1},
    {"diff --git \n", 1},
    {"diff --git i/one.c w/one.c\nindex 1..2 100644\n--- i/one.c\n+++ w/one.c\n", 3},
    {"diff --git a/one.c a/one.c\nindex 1..2 100644\n--- a/one.c\n+++ a/one.c\n", 4},
    {"diff --git b/one.c b/one.c\nindex 1..2 100644\n--- b/one.c\n+++ b/one.c\n", 3},
    {"diff --git i/run.sh w/run.sh\nold mode 100644\nnew mode 100755\n", 1},
    {"diff --git a/run.sh a/run.sh\nold mode 100644\nnew mode 100755\n", 1},
    {"diff --git b/run.sh b/run.sh\nold mode 100644\nnew mode 100755\n", 1},
    {"diff --git a/one.c b/one.c\nrename from a/one.c\nrename to b/one.c\n--- a/one.c\n+++ b/one.c\n", 4},
};

static const refused_case refused_after_file_line[REFUSED_LATER] = {
    {"what is this\n", 2},
    {"old mode 100644\n", 1},
    {"new mode 100644\n", 1},
    {"old mode 100648\n", 2},
    {"old mode 1006440\n", 2},
    {"--- \n", 2},
    {"--- a/\n", 2},
    {"rename from \"on\\qe\"\n", 2},
    {"rename from \"on\\400\"\n", 2},
    {"rename from \"on\\12\"\n", 2},
    {"rename from \"on\\128\"\n", 2},
    {"rename from \"on\"e\"\n", 2},
    {"rename from \"one\n", 2},
    {"GIT binary patch\nliteral 3\nnot data\n", 4},
    {"@@ -1 +1\n-a\n+b\n", 2},
    {"@@ -1,2 +1,2 @@\n a\n", 4},
    {"@@ -1 +1 @@\n-a\n+b\n+c\n", 5},
    {"@@ -1 +1 @@\n-a\n-b\n", 4},
    {"@@ -1 +1 @@\n+a\n+b\n", 4},
    {"@@ -1,4 +0,0 @@\n-a\n-b\n-c\n-d\n@@ -1 +4294967293 @@\n a\n", 7},
    {"@@ -1 +0,0 @@\n a\n", 3},
    {"@@ -1 +1 @@\n*a\n", 3},
    {"@@ -1 +1 @@\n a\n\\ Something else\n", 4},
    {"@@ -1 +1 @@\n a\n\\ No newline at end of file\n\\ No newline at end of file\n", 5},
    {"@@ -0 +1 @@\n a\n", 2},
    {"@@ -1,0 +1,0 @@\n", 2},
    {"@@ -4294967294 +4294967294 @@\n a\n", 2},
    {"@@ -18446744073709551617 +1 @@\n a\n", 2},
    {"@@ -5 +5 @@\n a\n@@ -5 +6 @@\n a\n", 4},
    {"@@ -5 +5 @@\n a\n@@ -7 +8 @@\n a\n", 4},
};

static diffrows g_rows;
static char g_patch[ROOM];

static void begin(core_buf_t *patch, const char *text) {
    (void)core_buf_init(patch, g_patch, sizeof g_patch);
    core_buf_put_str(patch, core_str_from_cstr(text));
}

static void begin_file(core_buf_t *patch, const char *text) {
    begin(patch, file_line);
    core_buf_put_str(patch, core_str_from_cstr(text));
}

static diffrows_result index_file(const char *text) {
    core_buf_t patch;
    begin_file(&patch, text);
    return diffrows_index(&g_rows, core_buf_str(&patch));
}

static void check_answer(ctest_t *test, const core_buf_t *patch, diffrows_answer answer, uint64_t number) {
    diffrows_result result = diffrows_index(&g_rows, core_buf_str(patch));
    CHECK(test, !core_buf_overflow(patch));
    CHECK_EQ_U64(test, result.answer, answer);
    CHECK_EQ_U64(test, result.number, number);
    CHECK_EQ_U64(test, g_rows.row_count, answer == DIFFROWS_READ ? number : 0);
}

static void t_what_is_not_understood_is_refused_with_its_line(ctest_t *test) {
    for (size_t index = 0; index < REFUSED; index++) {
        diffrows_result result = diffrows_kit_index(&g_rows, refused[index].patch);
        CHECK_EQ_U64(test, result.answer, DIFFROWS_NOT_UNDERSTOOD);
        CHECK_EQ_U64(test, result.number, refused[index].line);
    }
    for (size_t index = 0; index < REFUSED_LATER; index++) {
        diffrows_result result = index_file(refused_after_file_line[index].patch);
        CHECK_EQ_U64(test, result.answer, DIFFROWS_NOT_UNDERSTOOD);
        CHECK_EQ_U64(test, result.number, refused_after_file_line[index].line);
    }
}

static void t_nothing_is_read_behind_the_end(ctest_t *test) {
    core_str_t patch = core_str_from_cstr("diff --git a/one b/one\n@@ -1,2 +1,2 @@\n a\n b\n");
    CHECK_EQ_U64(test, diffrows_index(&g_rows, patch).answer, DIFFROWS_READ);
    patch.len -= 3;
    CHECK_EQ_U64(test, diffrows_index(&g_rows, patch).answer, DIFFROWS_NOT_UNDERSTOOD);
}

static void t_a_refused_patch_leaves_no_rows(ctest_t *test) {
    diffrows_target target = {0};
    diffrows_line line;
    uint32_t row;
    CHECK_EQ_U64(test, index_file("").number, 1);
    CHECK_EQ_U64(test, index_file("what\n").answer, DIFFROWS_NOT_UNDERSTOOD);
    CHECK_EQ_U64(test, diffrows_window(&g_rows, 0, 1, &line), 0);
    CHECK(test, !diffrows_place(&g_rows, 0, &target));
    CHECK(test, !diffrows_row(&g_rows, &target, &row));
    CHECK(test, !diffrows_unfold(&g_rows, 0));
}

static void t_an_empty_patch_has_no_rows(ctest_t *test) {
    diffrows_result result = diffrows_index(&g_rows, (core_str_t){0});
    CHECK_EQ_U64(test, result.answer, DIFFROWS_READ);
    CHECK_EQ_U64(test, result.number, 0);
}

static void t_the_limit_of_files(ctest_t *test) {
    core_buf_t patch;
    begin(&patch, "");
    for (uint32_t file = 0; file < DIFFROWS_FILES; file++) core_buf_put_str(&patch, core_str_from_cstr(file_line));
    check_answer(test, &patch, DIFFROWS_READ, DIFFROWS_FILES);
    for (uint32_t file = 0; file < 2; file++) core_buf_put_str(&patch, core_str_from_cstr(file_line));
    check_answer(test, &patch, DIFFROWS_TOO_MANY_FILES, DIFFROWS_FILES + 2);
}

static void put_hunk(core_buf_t *patch, uint32_t line) {
    core_buf_put_str(patch, core_str_from_cstr("@@ -"));
    core_buf_put_u64(patch, line);
    core_buf_put_str(patch, core_str_from_cstr(" +"));
    core_buf_put_u64(patch, line);
    core_buf_put_str(patch, core_str_from_cstr(" @@\n-a\n+b\n"));
}

static void t_the_limit_of_hunks(ctest_t *test) {
    core_buf_t patch;
    begin_file(&patch, "");
    for (uint32_t line = 1; line <= DIFFROWS_HUNKS; line++) put_hunk(&patch, line);
    check_answer(test, &patch, DIFFROWS_READ, 1 + 2 * DIFFROWS_HUNKS);
    put_hunk(&patch, DIFFROWS_HUNKS + 1);
    put_hunk(&patch, DIFFROWS_HUNKS + 2);
    check_answer(test, &patch, DIFFROWS_TOO_MANY_HUNKS, DIFFROWS_HUNKS + 2);
}

static void t_the_limit_of_bytes(ctest_t *test) {
    core_str_t patch = {.ptr = g_patch, .len = DIFFROWS_PATCH_BYTES};
    core_buf_t start;
    diffrows_result result;
    begin_file(&start, "@@ -0,0 +1 @@\n+");
    memset(g_patch + core_buf_len(&start), 'x', sizeof g_patch - core_buf_len(&start));
    CHECK_EQ_U64(test, diffrows_index(&g_rows, patch).answer, DIFFROWS_READ);
    CHECK(test, diffrows_kit_line(&g_rows, 1)->cut);
    patch.len++;
    result = diffrows_index(&g_rows, patch);
    CHECK_EQ_U64(test, result.answer, DIFFROWS_TOO_LONG);
    CHECK_EQ_U64(test, result.number, DIFFROWS_PATCH_BYTES + 1);
}

static void t_parts_beyond_the_limit_of_folds_stay_open(ctest_t *test) {
    core_buf_t patch;
    uint32_t runs = DIFFROWS_FOLDS + 2;
    begin_file(&patch, "@@ -1,");
    core_buf_put_u64(&patch, runs * RUN);
    core_buf_put_str(&patch, core_str_from_cstr(" +1,"));
    core_buf_put_u64(&patch, runs * (RUN + 1));
    core_buf_put_str(&patch, core_str_from_cstr(" @@\n"));
    for (uint32_t run = 0; run < runs; run++) core_buf_put_str(&patch, core_str_from_cstr("+a\n \n \n \n \n \n \n \n \n \n"));
    check_answer(test, &patch, DIFFROWS_READ, 1 + DIFFROWS_FOLDS * (1 + 3 + 1 + 3) + 2 * (1 + RUN));
    CHECK_EQ_U64(test, diffrows_kit_unfold_all(&g_rows), DIFFROWS_FOLDS);
    CHECK_EQ_U64(test, g_rows.row_count, 1 + runs * (1 + RUN));
}

CTEST_SUITE("diffrows_limit",
            {"what_is_not_understood_is_refused_with_its_line", t_what_is_not_understood_is_refused_with_its_line},
            {"nothing_is_read_behind_the_end", t_nothing_is_read_behind_the_end},
            {"a_refused_patch_leaves_no_rows", t_a_refused_patch_leaves_no_rows},
            {"an_empty_patch_has_no_rows", t_an_empty_patch_has_no_rows}, {"the_limit_of_files", t_the_limit_of_files},
            {"the_limit_of_hunks", t_the_limit_of_hunks}, {"the_limit_of_bytes", t_the_limit_of_bytes},
            {"parts_beyond_the_limit_of_folds_stay_open", t_parts_beyond_the_limit_of_folds_stay_open})
