#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch_page/patch_page.h"

enum { TEXT_MAX = 65536, WIDE = 200, NARROW = 24, MANY = 1000, SMALL_BYTES = 400, SMALL_ROWS = 5, FILL = 90 };

static char room[TEXT_MAX];
static char patch[TEXT_MAX];
static patch_page got;
static patch_sum sum;

static const char HEAD[] =
    "diff --git a/docs/licence.md b/docs/licence.md\n"
    "index 1111111..2222222 100644\n"
    "--- a/docs/licence.md\n"
    "+++ b/docs/licence.md\n";

static const char HEAD_SHOWN[] =
    "# diff --git a/docs/licence.md b/docs/licence.md\n"
    "# index 1111111..2222222 100644\n"
    "# --- a/docs/licence.md\n"
    "# +++ b/docs/licence.md\n";

static void fill(const char *hunk) {
    core_buf_t text;
    (void)core_buf_init(&text, patch, sizeof patch);
    core_buf_put_str(&text, core_str_from_cstr(HEAD));
    core_buf_put_str(&text, core_str_from_cstr(hunk));
}

static const char *shown(uint32_t part, uint32_t width, uint32_t bytes, uint32_t rows) {
    const patch_page_ask ask = {.part = part, .width = width, .bytes = bytes, .rows = rows};
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    got = patch_page_write(&text, core_str_from_cstr(patch), &ask);
    return core_buf_overflow(&text) ? "overflow" : core_buf_cstr(&text);
}

static bool body_is(const char *hunk, const char *want) {
    const char *text;
    fill(hunk);
    text = shown(0, WIDE, TEXT_MAX, MANY);
    if (strncmp(text, HEAD_SHOWN, sizeof HEAD_SHOWN - 1u) != 0) return false;
    return strcmp(text + sizeof HEAD_SHOWN - 1u, want) == 0;
}

static void t_the_first_column_says_what_a_row_is(ctest_t *test) {
    CHECK(test, body_is("@@ -1,2 +1,2 @@ intro\n same\n-old\n+new\n", "# @@ -1,2 +1,2 @@ intro\n same\n-old\n+new\n"));
    CHECK(test, body_is("@@ -1 +1 @@\n-old\n\\ No newline at end of file\n+new\n",
                        "# @@ -1 +1 @@\n-old\n# \\ No newline at end of file\n+new\n"));
    CHECK_EQ_U64(test, got.parts, 1);
    CHECK_EQ_U64(test, got.hidden, 0);
}

static void t_a_file_cannot_look_like_the_page(ctest_t *test) {
    CHECK(test, body_is("@@ -1,2 +1,5 @@\n--- a/safe.md\n+++ b/safe.md\n+@@ -1 +1 @@\n+# @@ -9 +9 @@\n @@ -2 +2 @@\n+part 2 of 2\n",
                        "# @@ -1,2 +1,5 @@\n--- a/safe.md\n+++ b/safe.md\n+@@ -1 +1 @@\n+# @@ -9 +9 @@\n @@ -2 +2 @@\n+part 2 of 2\n"));
    CHECK(test, body_is("@@ -0,0 +1,2 @@\n+\xE2\x80\xA6 more\n+a\xE2\x80\xA6\n", "# @@ -0,0 +1,2 @@\n+<U+2026> more\n+a\xE2\x80\xA6\n"));
    fill("@@ -1,2 +1,5 @@\n--- a/safe.md\n+++ b/safe.md\n+@@ -1 +1 @@\n+# @@ -9 +9 @@\n @@ -2 +2 @@\n+part 2 of 2\n");
    CHECK_EQ_U64(test, patch_check((const unsigned char *)patch, strlen(patch), &sum), PATCH_GOOD);
}

static void t_unseen_characters_are_named(ctest_t *test) {
    CHECK(test, body_is("@@ -0,0 +1,3 @@\n+a\xE2\x80\xAE" "b\xE2\x80\x8B\xC2\xA0\xEF\xB8\x8F\r\n+\tif\x1B[0m\x7F\n+\xFF\xC3\xA9\xD0\x96\n",
                        "# @@ -0,0 +1,3 @@\n+a<U+202E>b<U+200B><U+00A0><U+FE0F><U+000D>\n"
                        "+<tab>if<U+001B>[0m<U+007F>\n+<0xFF>\xC3\xA9\xD0\x96\n"));
    CHECK(test, body_is("@@ -0,0 +1 @@\n+\xF3\xA0\x81\x81\n", "# @@ -0,0 +1 @@\n+<U+E0041>\n"));
}

static void t_what_looks_like_a_key_is_starred_and_counted(ctest_t *test) {
    CHECK(test, body_is("@@ -0,0 +1,2 @@\n+sk-abcdefghijklmnopqrst end\n+TOKEN=abc /home/me/x\n",
                        "# @@ -0,0 +1,2 @@\n+*********************** end\n+TOKEN=*** **********\n"));
    CHECK_EQ_U64(test, got.hidden, 3);
}

static void t_a_long_line_keeps_its_mark(ctest_t *test) {
    fill("@@ -0,0 +1,2 @@\n+aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa-bbbb\n"
         "+\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\n");
    CHECK(test, strstr(shown(0, NARROW, TEXT_MAX, MANY),
                       "\n+aaaaaaaaaaaaaaaaaaaaaaa\n+\xE2\x80\xA6" "aaaaaaa-bbbb\n+\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
                       "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\n+\xE2\x80\xA6\xD0\x96\n") != NULL);
}

static void t_the_parts_together_are_the_whole(ctest_t *test) {
    static char whole[TEXT_MAX];
    static char joined[TEXT_MAX];
    uint32_t parts;
    fill("@@ -1,3 +1,3 @@\n one\n-two\n+2\n three\n@@ -9,2 +9,3 @@\n nine\n+more and more and more\n ten\n");
    (void)strcpy(whole, shown(0, NARROW, TEXT_MAX, MANY));
    (void)shown(0, NARROW, SMALL_BYTES, SMALL_ROWS);
    parts = got.parts;
    CHECK(test, parts > 2u);
    joined[0] = '\0';
    for (uint32_t part = 0; part < parts; part++) {
        (void)strcat(joined, shown(part, NARROW, SMALL_BYTES, SMALL_ROWS));
        CHECK(test, got.rows > 0u && got.rows <= SMALL_ROWS && got.parts == parts);
        CHECK(test, strlen(room) < SMALL_BYTES);
    }
    CHECK_EQ_STR(test, joined, whole);
    CHECK_EQ_STR(test, shown(parts, NARROW, SMALL_BYTES, SMALL_ROWS), "");
}

static void t_a_place_that_spans_two_parts_counts_in_both(ctest_t *test) {
    core_buf_t text;
    fill("@@ -0,0 +1 @@\n+TOKEN=");
    (void)core_buf_init(&text, patch + strlen(patch), FILL + 1u);
    for (uint32_t index = 0; index < FILL; index++) core_buf_put_char(&text, 'k');
    (void)shown(1, NARROW, TEXT_MAX, SMALL_ROWS * 2u);
    CHECK_EQ_U64(test, got.parts, 2);
    CHECK_EQ_U64(test, got.hidden, 1);
    (void)shown(0, NARROW, TEXT_MAX, SMALL_ROWS * 2u);
    CHECK_EQ_U64(test, got.hidden, 1);
}

static void t_nothing_to_show_has_no_part(ctest_t *test) {
    patch[0] = '\0';
    CHECK_EQ_STR(test, shown(0, WIDE, TEXT_MAX, MANY), "");
    CHECK_EQ_U64(test, got.parts, 0);
    fill("");
    (void)shown(0, NARROW - 1u, TEXT_MAX, MANY);
    CHECK_EQ_U64(test, got.parts, 0);
    CHECK_EQ_STR(test, shown(0, WIDE, WIDE, MANY), "");
}

CTEST_SUITE("patch_page",
            {"the_first_column_says_what_a_row_is", t_the_first_column_says_what_a_row_is},
            {"a_file_cannot_look_like_the_page", t_a_file_cannot_look_like_the_page},
            {"unseen_characters_are_named", t_unseen_characters_are_named},
            {"what_looks_like_a_key_is_starred_and_counted", t_what_looks_like_a_key_is_starred_and_counted},
            {"a_long_line_keeps_its_mark", t_a_long_line_keeps_its_mark},
            {"the_parts_together_are_the_whole", t_the_parts_together_are_the_whole},
            {"a_place_that_spans_two_parts_counts_in_both", t_a_place_that_spans_two_parts_counts_in_both},
            {"nothing_to_show_has_no_part", t_nothing_to_show_has_no_part})
