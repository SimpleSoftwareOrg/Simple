#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"

enum { TEST_BIG_BYTES = PATCH_BYTES_MAX + 1, TEST_HASH_BYTES = 40 };

static char g_buffer[TEST_BIG_BYTES];
static patch_sum g_sum;
static patch_sum g_full;
static patch_sum g_part;

static const char patch_one[] =
    "diff --git a/new.txt b/new.txt\n"
    "new file mode 100644\n"
    "index 0000000..1111111\n"
    "--- /dev/null\n"
    "+++ b/new.txt\n"
    "@@ -0,0 +1,2 @@\n"
    "+hello\n"
    "+world\n"
    "diff --git a/mod.txt b/mod.txt\n"
    "index 2222222..3333333 100644\n"
    "--- a/mod.txt\n"
    "+++ b/mod.txt\n"
    "@@ -1,2 +1,3 @@\n"
    " keep\n"
    "-old\n"
    "+new\n"
    "+more\n"
    "@@ -5 +6 @@\n"
    "-gone\n"
    "+back\n"
    "diff --git a/del.txt b/del.txt\n"
    "deleted file mode 100644\n"
    "index 4444444..0000000\n"
    "--- a/del.txt\n"
    "+++ /dev/null\n"
    "@@ -1,2 +0,0 @@\n"
    "-bye\n"
    "-";

static const char patch_three[] =
    "diff --git a/keep.txt b/keep.txt\n"
    "index 0000000..1111111 100644\n"
    "--- a/keep.txt\n"
    "+++ b/keep.txt\n"
    "@@ -1,2 +1,2 @@\n"
    " diff --git a/.github/x b/.github/x\n"
    "--- a/x\n"
    "++++ b/.github/x\n";

static const char patch_eof_after[] =
    "diff --git a/x b/x\n"
    "index 0000000..1111111 100644\n"
    "--- a/x\n"
    "+++ b/x\n"
    "@@ -1 +1 @@\n"
    "-old\n"
    "+new\n"
    "\\ No newline at end of file\n";

static const char patch_eof_between[] =
    "diff --git a/x b/x\n"
    "index 0000000..1111111 100644\n"
    "--- a/x\n"
    "+++ b/x\n"
    "@@ -1 +1 @@\n"
    "-old\n"
    "\\ No newline at end of file\n"
    "+new\n";

static const char patch_mode_only[] =
    "diff --git a/run.sh b/run.sh\n"
    "old mode 100644\n"
    "new mode 100755\n";

static const char patch_empty_new[] =
    "diff --git a/empty b/empty\n"
    "new file mode 100644\n"
    "index 0000000..e69de29\n";

static const char patch_no_counts[] =
    "diff --git a/c b/c\n"
    "index 1111111..2222222 100644\n"
    "--- a/c\n"
    "+++ b/c\n"
    "@@ -1 +1 @@\n"
    "-old\n"
    "+new\n";

static const char patch_zero_old[] =
    "diff --git a/new b/new\n"
    "new file mode 100644\n"
    "index 0000000..2222222\n"
    "--- /dev/null\n"
    "+++ b/new\n"
    "@@ -0,0 +1,3 @@\n"
    "+a\n"
    "+b\n"
    "+c\n";

static const char empty_file[] =
    "diff --git a/f b/f\n"
    "new file mode 100644\n"
    "index 0000000..1111111\n";

static const char big_head[] =
    "diff --git a/f b/f\n"
    "new file mode 100644\n"
    "index 0000000..1111111\n"
    "--- /dev/null\n"
    "+++ b/f\n"
    "@@ -0,0 +1,1 @@\n"
    "+";

static const char no_mode[] =
    "diff --git a/x b/x\n"
    "index 1111111..2222222\n"
    "--- a/x\n"
    "+++ b/x\n"
    "@@ -1 +1 @@\n"
    "-old\n"
    "\\ No newline at end of file\n"
    "+new\n"
    "\\ No newline at end of file\n";

static const char no_index_line[] =
    "diff --git a/x b/x\n"
    "--- a/x\n"
    "+++ b/x\n"
    "@@ -1 +1 @@\n"
    "-old\n"
    "+new\n";

static const char mode_and_text[] =
    "diff --git a/run.sh b/run.sh\n"
    "old mode 100644\n"
    "new mode 100755\n"
    "index 1111111..2222222\n"
    "--- a/run.sh\n"
    "+++ b/run.sh\n"
    "@@ -1 +1 @@\n"
    "-old\n"
    "+new\n";

static const char change_tail[] =
    " 100644\n"
    "--- a/x\n"
    "+++ b/x\n"
    "@@ -1 +1 @@\n"
    "-old\n"
    "+new\n";

static size_t put_text(char *out, size_t offset, const char *text) {
    size_t size = strlen(text);
    memcpy(out + offset, text, size);
    return offset + size;
}

static size_t put_repeat(char *out, size_t offset, char byte, size_t count) {
    for (size_t index = 0; index < count; index++) {
        out[offset + index] = byte;
    }
    return offset + count;
}

static size_t put_min_files(char *out, size_t count) {
    size_t offset = 0;
    for (size_t index = 0; index < count; index++) {
        offset = put_text(out, offset, empty_file);
    }
    return offset;
}

static size_t put_big_patch(char *out, size_t total) {
    size_t head_len = strlen(big_head);
    memcpy(out, big_head, head_len);
    for (size_t offset = head_len; offset < total; offset++) {
        out[offset] = 'a';
    }
    return total;
}

static size_t put_long_file(char *out, size_t offset) {
    offset = put_text(out, offset, "diff --git a/");
    offset = put_repeat(out, offset, 'a', 200);
    offset = put_text(out, offset, " b/");
    offset = put_repeat(out, offset, 'a', 200);
    offset = put_text(out, offset,
                      "\nnew file mode 100644\nindex 0000000..1111111\n--- /dev/null\n+++ b/");
    offset = put_repeat(out, offset, 'a', 200);
    offset = put_text(out, offset, "\n@@ -0,0 +1 @@\n+x\n");
    return offset;
}

static void check_ok(ctest_t *test, const char *text, uint32_t added, uint32_t removed) {
    uint8_t verdict = patch_check((const unsigned char *)text, strlen(text), &g_sum);
    CHECK_EQ_I64(test, verdict, PATCH_GOOD);
    CHECK_EQ_U64(test, g_sum.files, 1);
    CHECK_EQ_U64(test, g_sum.added, added);
    CHECK_EQ_U64(test, g_sum.removed, removed);
    CHECK_EQ_U64(test, g_sum.bad_file, PATCH_NO_FILE);
}

static void check_second(ctest_t *test, const char *tail, uint8_t want) {
    size_t offset = put_text(g_buffer, 0, empty_file);
    offset = put_text(g_buffer, offset, tail);
    uint8_t verdict = patch_check((const unsigned char *)g_buffer, offset, &g_sum);
    CHECK_EQ_I64(test, verdict, want);
    CHECK_EQ_U64(test, g_sum.bad_file, 1);
    CHECK_EQ_U64(test, g_sum.files, 1);
}

static void check_many_files(ctest_t *test) {
    size_t size = put_min_files(g_buffer, PATCH_FILES_MAX + 1u);
    CHECK_EQ_I64(test, patch_check((const unsigned char *)g_buffer, size, &g_sum), PATCH_MANY_FILES);
    CHECK_EQ_U64(test, g_sum.files, PATCH_FILES_MAX);
    CHECK_EQ_U64(test, g_sum.bad_file, PATCH_FILES_MAX);
}

static void check_too_large(ctest_t *test) {
    size_t size = put_big_patch(g_buffer, PATCH_BYTES_MAX + 1u);
    CHECK_EQ_I64(test, patch_check((const unsigned char *)g_buffer, size, &g_sum), PATCH_TOO_LARGE);
    CHECK_EQ_U64(test, g_sum.bad_file, PATCH_NO_FILE);
    CHECK_EQ_U64(test, g_sum.files, 0);
}

static void check_malformed(ctest_t *test, const char *text) {
    CHECK_EQ_I64(test, patch_check((const unsigned char *)text, strlen(text), &g_sum), PATCH_MALFORMED);
    CHECK_EQ_U64(test, g_sum.bad_file, 0);
    CHECK_EQ_U64(test, g_sum.files, 0);
}

static bool same_result(const patch_sum *left, const patch_sum *right) {
    return left->added == right->added && left->removed == right->removed && left->files == right->files &&
           left->rows_bytes == right->rows_bytes && memcmp(left->rows, right->rows, left->rows_bytes) == 0;
}

static void t_a_good_patch_reports_counts_and_rows(ctest_t *test) {
    static const char rows[] = "A 2 0 new.txt\nM 3 2 mod.txt\nD 0 2 del.txt\n";
    memset(&g_sum, 0xA5, sizeof g_sum);
    uint8_t verdict = patch_check((const unsigned char *)patch_one, strlen(patch_one), &g_sum);
    CHECK_EQ_I64(test, verdict, PATCH_GOOD);
    CHECK_EQ_U64(test, g_sum.added, 5);
    CHECK_EQ_U64(test, g_sum.removed, 4);
    CHECK_EQ_U64(test, g_sum.files, 3);
    CHECK_EQ_U64(test, g_sum.bad_file, PATCH_NO_FILE);
    CHECK_EQ_U64(test, g_sum.rows_bytes, strlen(rows));
    CHECK(test, memcmp(g_sum.rows, rows, strlen(rows)) == 0);
}

static void t_one_patch_per_verdict(ctest_t *test) {
    CHECK_EQ_I64(test, patch_check((const unsigned char *)"", 0, &g_sum), PATCH_EMPTY);
    CHECK_EQ_U64(test, g_sum.bad_file, PATCH_NO_FILE);
    check_second(test, "diff --git a/x b/y\n", PATCH_MALFORMED);
    check_many_files(test);
    check_second(test, "diff --git a/.github/x b/.github/x\n", PATCH_DENIED);
    check_second(test, "diff --git a/link b/link\nnew file mode 120000\n", PATCH_LINK);
    check_second(test, "diff --git a/sub b/sub\nnew file mode 160000\n", PATCH_SUBMODULE);
    check_second(test, "diff --git a/bin b/bin\nindex 0000000..1111111 100644\nGIT binary patch\n", PATCH_BINARY);
    check_second(test, "diff --git a/./x b/./x\n", PATCH_ODD_PATH);
    check_too_large(test);
    check_second(test, "diff --git a/mode b/mode\nnew file mode 100600\n", PATCH_BAD_MODE);
}

static patch_verdict verdict_of_line(char mark, const char *text) {
    static char patch[512];
    const char *counts = mark == '+' ? "-0,0 +1" : "-1 +0,0";
    int len = snprintf(patch, sizeof patch,
                       "diff --git a/x b/x\nindex 0000000..1111111 100644\n--- a/x\n+++ b/x\n@@ %s @@\n%c%s\n", counts, mark, text);
    return patch_check((const unsigned char *)patch, (size_t)len, &g_sum);
}

static void t_added_bytes_that_are_no_text_are_a_binary_file(ctest_t *test) {
    static const char *const texts[] = {"plain", "", "a\tb", "a\r", "\r", "\xC3\xBC", "\xC2\xA0", "\xE2\x82\xAC and \xF0\x9F\x99\x82",
                                        "\xE2\x80\xA9", "\xE2\x80\xAF", "\xE2\x81\xA5", "\xE2\x81\xAA"};
    static const char *const bytes[] = {"\x01", "a\x1B[0m", "a\fb", "\x7F", "a\rb", "\r\r", "\xC2\x80", "\xC2\x9B", "\xFF", "\xC3", "a\x80",
                                        "\xED\xA0\x80", "\xC0\xAF", "x\x9C\xCB\x48", "\xE2\x80\xAA", "a\xE2\x80\xAE", "\xE2\x81\xA6", "\xE2\x81\xA9-"};
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) CHECK_EQ_I64(test, verdict_of_line('+', texts[index]), PATCH_GOOD);
    for (size_t index = 0; index < sizeof bytes / sizeof bytes[0]; index++) {
        CHECK_EQ_I64(test, verdict_of_line('+', bytes[index]), PATCH_BINARY);
        CHECK_EQ_U64(test, g_sum.bad_file, 0u);
        CHECK_EQ_I64(test, verdict_of_line('-', bytes[index]), PATCH_GOOD);
    }
}

static unsigned char g_large[PATCH_BYTES_MAX + 1];

static size_t large_patch(size_t filler) {
    static const char head[] = "diff --git a/x b/x\nindex 0000000..1111111 100644\n--- a/x\n+++ b/x\n@@ -0,0 +1 @@ cut \xC3\n+";
    size_t len = sizeof head - 1u;
    memcpy(g_large, head, len);
    memset(g_large + len, 'a', filler);
    len += filler;
    while (len + 4u <= PATCH_BYTES_MAX) {
        memcpy(g_large + len, "\xE2\x82\xAC", 3u);
        len += 3u;
    }
    g_large[len] = '\n';
    return len + 1u;
}

static void t_a_letter_may_lie_across_any_border(ctest_t *test) {
    for (size_t filler = 0; filler < 3u; filler++) {
        size_t len = large_patch(filler);
        CHECK_EQ_I64(test, patch_check(g_large, len, &g_sum), PATCH_GOOD);
        CHECK(test, len + 3u > PATCH_BYTES_MAX);
        CHECK_EQ_I64(test, patch_check(g_large, len - 2u, &g_sum), PATCH_BINARY);
    }
    CHECK_EQ_I64(test, patch_check(g_large, PATCH_BYTES_MAX + 1u, &g_sum), PATCH_TOO_LARGE);
}

static void t_body_text_that_looks_like_headers_is_body(ctest_t *test) {
    check_ok(test, patch_three, 1, 1);
}

static void t_no_newline_marker_after_and_between_lines(ctest_t *test) {
    check_ok(test, patch_eof_after, 1, 1);
    check_ok(test, patch_eof_between, 1, 1);
}

static void t_mode_only_empty_file_and_hunk_counts(ctest_t *test) {
    check_ok(test, patch_mode_only, 0, 0);
    check_ok(test, patch_empty_new, 0, 0);
    check_ok(test, patch_no_counts, 1, 1);
    check_ok(test, patch_zero_old, 3, 0);
}

static void t_bad_halves_and_bad_plus_path_are_malformed(ctest_t *test) {
    check_malformed(test, "diff --git a/x b/y\n");
    check_malformed(test,
                    "diff --git a/x b/x\n"
                    "index 0000000..1111111 100644\n"
                    "--- a/x\n"
                    "+++ b/y\n"
                    "@@ -1 +1 @@\n"
                    "-old\n"
                    "+new\n");
}

static void t_a_change_without_a_mode_is_refused(ctest_t *test) {
    check_second(test, no_mode, PATCH_BAD_MODE);
    check_second(test, no_index_line, PATCH_BAD_MODE);
    check_ok(test, mode_and_text, 1, 1);
}

static uint8_t check_hash_sizes(size_t left, size_t right) {
    size_t size = put_text(g_buffer, 0, "diff --git a/x b/x\nindex ");
    size = put_repeat(g_buffer, size, '1', left);
    size = put_text(g_buffer, size, "..");
    size = put_repeat(g_buffer, size, '2', right);
    size = put_text(g_buffer, size, change_tail);
    return patch_check((const unsigned char *)g_buffer, size, &g_sum);
}

static void t_an_index_line_with_a_long_hash_is_malformed(ctest_t *test) {
    CHECK_EQ_I64(test, check_hash_sizes(TEST_HASH_BYTES, TEST_HASH_BYTES), PATCH_GOOD);
    CHECK_EQ_I64(test, check_hash_sizes(TEST_HASH_BYTES + 1u, TEST_HASH_BYTES), PATCH_MALFORMED);
    CHECK_EQ_I64(test, check_hash_sizes(TEST_HASH_BYTES, TEST_HASH_BYTES + 1u), PATCH_MALFORMED);
}

static void t_a_header_line_without_its_newline_is_malformed(ctest_t *test) {
    check_second(test, "diff --git a/n b/n\nnew file mode 100644", PATCH_MALFORMED);
    check_second(test, "diff --git a/x b/x\nold mode 100644\nnew mode 100755", PATCH_MALFORMED);
}

static void t_file_and_byte_limits(ctest_t *test) {
    size_t size = put_min_files(g_buffer, PATCH_FILES_MAX);
    CHECK_EQ_I64(test, patch_check((const unsigned char *)g_buffer, size, &g_sum), PATCH_GOOD);
    CHECK_EQ_U64(test, g_sum.files, PATCH_FILES_MAX);
    check_many_files(test);
    size = put_big_patch(g_buffer, PATCH_BYTES_MAX);
    CHECK_EQ_I64(test, patch_check((const unsigned char *)g_buffer, size, &g_sum), PATCH_GOOD);
    CHECK_EQ_U64(test, g_sum.added, 1);
    check_too_large(test);
}

static void t_every_proper_prefix_of_the_good_patch_stays_safe(ctest_t *test) {
    size_t size = strlen(patch_one);
    uint8_t verdict = patch_check((const unsigned char *)patch_one, size, &g_full);
    CHECK_EQ_I64(test, verdict, PATCH_GOOD);
    for (size_t len = 0; len < size; len++) {
        verdict = patch_check((const unsigned char *)patch_one, len, &g_part);
        CHECK(test, verdict <= PATCH_BAD_MODE);
        CHECK(test, g_part.rows_bytes <= PATCH_ROWS_BYTES);
        CHECK(test, g_part.files <= PATCH_FILES_MAX);
        if (verdict == PATCH_GOOD) {
            CHECK(test, !same_result(&g_part, &g_full));
        }
    }
}

static void t_rows_overflow_keeps_whole_rows(ctest_t *test) {
    size_t size = 0;
    for (size_t index = 0; index < PATCH_FILES_MAX; index++) {
        size = put_long_file(g_buffer, size);
    }
    CHECK_EQ_I64(test, patch_check((const unsigned char *)g_buffer, size, &g_sum), PATCH_GOOD);
    CHECK_EQ_U64(test, g_sum.files, PATCH_FILES_MAX);
    CHECK(test, g_sum.rows_bytes <= PATCH_ROWS_BYTES);
    CHECK(test, g_sum.rows_bytes > 0);
    CHECK_EQ_I64(test, g_sum.rows[g_sum.rows_bytes - 1u], '\n');
}

CTEST_SUITE("patch_check",
            {"a_good_patch_reports_counts_and_rows", t_a_good_patch_reports_counts_and_rows},
            {"one_patch_per_verdict", t_one_patch_per_verdict},
            {"added_bytes_that_are_no_text_are_a_binary_file", t_added_bytes_that_are_no_text_are_a_binary_file},
            {"a_letter_may_lie_across_any_border", t_a_letter_may_lie_across_any_border},
            {"body_text_that_looks_like_headers_is_body", t_body_text_that_looks_like_headers_is_body},
            {"no_newline_marker_after_and_between_lines", t_no_newline_marker_after_and_between_lines},
            {"mode_only_empty_file_and_hunk_counts", t_mode_only_empty_file_and_hunk_counts},
            {"bad_halves_and_bad_plus_path_are_malformed", t_bad_halves_and_bad_plus_path_are_malformed},
            {"a_change_without_a_mode_is_refused", t_a_change_without_a_mode_is_refused},
            {"an_index_line_with_a_long_hash_is_malformed", t_an_index_line_with_a_long_hash_is_malformed},
            {"a_header_line_without_its_newline_is_malformed", t_a_header_line_without_its_newline_is_malformed},
            {"file_and_byte_limits", t_file_and_byte_limits},
            {"every_proper_prefix_of_the_good_patch_stays_safe", t_every_proper_prefix_of_the_good_patch_stays_safe},
            {"rows_overflow_keeps_whole_rows", t_rows_overflow_keeps_whole_rows})
