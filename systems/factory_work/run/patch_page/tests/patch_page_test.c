#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch_page/patch_page.h"

enum { TEXT_MAX = 65536, WIDE = 200, NARROW = 24, MANY = 1000, SMALL_BYTES = 400, SMALL_ROWS = 5, LONG_LINE = 400, EXACT_BYTES = 99, EXACT_ROWS = 3 };

enum { TENS = 10, PAGE_WIDTH = 72, PAGE_BYTES = 8000, PAGE_LINES = 240, FAR = 400, NEAR = 100 };

static char room[TEXT_MAX];
static char bare[TEXT_MAX];
static uint32_t last_line;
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

static size_t gutter_of(void) {
    uint32_t lines = 0;
    size_t digits = 1;
    for (const char *place = patch; *place != '\0'; place++) lines += *place == '\n' ? 1u : 0u;
    for (; lines >= TENS; lines /= TENS) digits++;
    return digits + 3u;
}

static bool is_next(const char *row, size_t gutter) {
    size_t place = 1;
    uint32_t number = 0;
    while (place < gutter && row[place] == ' ') place++;
    for (; row[place] >= '0' && row[place] <= '9' && place < gutter; place++) number = number * TENS + (uint32_t)row[place] - '0';
    if (place != gutter || row[gutter] != ' ') return false;
    if (number == 0u) return true;
    last_line++;
    return number == last_line;
}

static const char *without_numbers(const char *text) {
    size_t gutter = gutter_of();
    core_buf_t into;
    (void)core_buf_init(&into, bare, sizeof bare);
    while (*text != '\0') {
        const char *end = strchr(text, '\n');
        if (end == NULL || !is_next(text, gutter - 1u)) return "a row without its number";
        core_buf_put_char(&into, text[0]);
        if (text[0] == '#' && text[gutter] != '\xE2') core_buf_put_char(&into, ' ');
        core_buf_put(&into, text + gutter, (size_t)(end + 1 - text) - gutter);
        text = end + 1;
    }
    return core_buf_cstr(&into);
}

static bool body_is(const char *hunk, const char *want) {
    const char *text;
    fill(hunk);
    last_line = 0;
    text = without_numbers(shown(0, WIDE, TEXT_MAX, MANY));
    if (strncmp(text, HEAD_SHOWN, sizeof HEAD_SHOWN - 1u) != 0) return false;
    return strcmp(text + sizeof HEAD_SHOWN - 1u, want) == 0;
}

static void t_the_first_column_says_what_a_row_is(ctest_t *test) {
    CHECK(test, body_is("@@ -1,2 +1,2 @@ intro\n same\n-old\n+new\n", "# @@ -1,2 +1,2 @@ intro\n same\n-old\n+new\n"));
    CHECK(test, body_is("@@ -1 +1 @@\n-old\n\\ No newline at end of file\n+new\n",
                        "# @@ -1 +1 @@\n-old\n# \\ No newline at end of file\n+new\n"));
    CHECK_EQ_U64(test, got.parts, 1);
    CHECK_EQ_U64(test, got.marked, 0);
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

static void t_a_mark_and_its_text_look_different(ctest_t *test) {
    CHECK(test, body_is("@@ -0,0 +1,4 @@\n+a <tab> b\n+a \t b\n+x = \"<U+202E>\";\n+x = \"\xE2\x80\xAE\";\n",
                        "# @@ -0,0 +1,4 @@\n+a <U+003C>tab> b\n+a <tab> b\n+x = \"<U+003C>U+202E>\";\n+x = \"<U+202E>\";\n"));
    CHECK(test, body_is("@@ -0,0 +1,3 @@\n+<0xFF>\n+\xFF\n+a<b, <table> <U <0\n",
                        "# @@ -0,0 +1,3 @@\n+<U+003C>0xFF>\n+<0xFF>\n+a<b, <table> <U <0\n"));
}

static void t_a_space_at_the_end_is_seen(ctest_t *test) {
    CHECK(test, body_is("@@ -1,2 +1,2 @@\n-end\n+end  \n \n", "# @@ -1,2 +1,2 @@\n-end\n+end <U+0020>\n \n"));
}

static void t_a_key_or_a_path_is_shown_and_pointed_at(ctest_t *test) {
    CHECK(test, body_is("@@ -1,3 +1,4 @@\n+sk-abcdefghijklmnopqrst end\n fine\n-/home/me/x\n+TOKEN=/a\n same\n",
                        "# @@ -1,3 +1,4 @@\n+sk-abcdefghijklmnopqrst end\n# ^ line 6 looks like a key or a path of this machine\n fine\n"
                        "-/home/me/x\n# ^ line 8 looks like a key or a path of this machine\n"
                        "+TOKEN=/a\n# ^ line 9 looks like a key or a path of this machine\n same\n"));
    CHECK_EQ_U64(test, got.marked, 3);
    CHECK(test, got.lines[0] == 6u && got.lines[1] == 8u && got.lines[2] == 9u && got.lines[3] == 0u);
}

static void t_a_short_word_after_a_slash_is_no_path(ctest_t *test) {
    CHECK(test, body_is("@@ -0,0 +1,3 @@\n+path \"/rows\" /div/ /^#/\n+/* ************ */\n+turnOffAllChecks();\n",
                        "# @@ -0,0 +1,3 @@\n+path \"/rows\" /div/ /^#/\n+/* ************ */\n+turnOffAllChecks();\n"));
    CHECK_EQ_U64(test, got.marked, 0);
}

static void t_only_the_first_places_are_named(ctest_t *test) {
    fill("@@ -0,0 +1,8 @@\n+/srv/a\n+/srv/a\n+/srv/a\n+/srv/a\n+/srv/a\n+/srv/a\n+/srv/a\n+/srv/a\n");
    (void)shown(1, NARROW, TEXT_MAX, SMALL_ROWS);
    CHECK(test, got.parts > 2u && got.marked == 8u && got.lines[0] == 6u && got.lines[PATCH_PAGE_LINES_MAX - 1] == 11u);
}

static void t_a_long_line_keeps_its_mark(ctest_t *test) {
    fill("@@ -0,0 +1,2 @@\n+aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa-bbbb\n"
         "+\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\n");
    CHECK(test, strstr(shown(0, NARROW, TEXT_MAX, MANY),
                       "\n+ 6 aaaaaaaaaaaaaaaaaaaa\n+   \xE2\x80\xA6" "aaaaaaaaaa-bbbb\n+ 7 \xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
                       "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\n+   \xE2\x80\xA6\xD0\x96\xD0\x96\n") != NULL);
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

static void t_the_bytes_end_a_part_too(ctest_t *test) {
    uint32_t rows = 0;
    uint32_t parts;
    memset(patch, 0, sizeof patch);
    fill("@@ -0,0 +1 @@\n+");
    memset(patch + strlen(patch), 'k', LONG_LINE);
    (void)shown(0, NARROW, EXACT_BYTES, MANY);
    parts = got.parts;
    CHECK(test, parts > 5u);
    for (uint32_t part = 0; part < parts; part++) {
        size_t len = strlen(shown(part, NARROW, EXACT_BYTES, MANY));
        CHECK(test, len > 0u && len <= EXACT_BYTES);
        CHECK(test, strncmp(room, "+   \xE2\x80\xA6", 7u) != 0 || part + 1u == got.parts || got.rows == EXACT_ROWS);
        rows += got.rows;
    }
    (void)shown(0, NARROW, TEXT_MAX, MANY);
    CHECK_EQ_U64(test, rows, got.rows);
}

static void t_the_number_is_the_line_of_the_patch(ctest_t *test) {
    fill("@@ -1,3 +1,5 @@\n six\n-seven\n+7\n+/home/me/x\n ten\n+kkkkkkkkkkkkkkkkkkkkkkkkk\n");
    CHECK(test, strstr(shown(0, NARROW, TEXT_MAX, MANY),
                       "#  5 @@ -1,3 +1,5 @@\n   6 six\n-  7 seven\n+  8 7\n+  9 /home/me/x\n#    ^ line 9 looks like\n") != NULL);
    CHECK(test, strstr(room, "\n  10 ten\n+ 11 kkkkkkkkkkkkkkkkkkk\n+    \xE2\x80\xA6kkkkkk\n") != NULL);
}

static uint32_t fill_many(uint32_t telling) {
    core_buf_t text;
    (void)core_buf_init(&text, patch, sizeof patch);
    core_buf_put_str(&text, core_str_from_cstr("@@ -0,0 +1,1000 @@\n"));
    for (uint32_t line = 2; line <= MANY + 1u; line++) {
        core_buf_put_str(&text, core_str_from_cstr(line % telling == 0u ? "+/srv/" : "+"));
        core_buf_put_u64(&text, line);
        core_buf_put_char(&text, '\n');
    }
    return MANY + 1u;
}

static void t_a_thousand_short_lines_are_whole(ctest_t *test) {
    uint32_t lines = fill_many(TEXT_MAX);
    uint32_t parts = 1;
    static char joined[TEXT_MAX];
    joined[0] = '\0';
    last_line = 0;
    for (uint32_t part = 0; part < parts; part++) {
        const char *text = shown(part, PAGE_WIDTH, PAGE_BYTES, PAGE_LINES);
        parts = got.parts;
        CHECK(test, got.rows > 0u && got.rows <= PAGE_LINES && strlen(text) <= PAGE_BYTES);
        (void)strcat(joined, without_numbers(text));
    }
    CHECK(test, parts == 5u && last_line == lines);
    CHECK(test, strncmp(joined, "# ", 2u) == 0 && strcmp(joined + 2, patch) == 0);
}

static void t_a_place_has_its_part(ctest_t *test) {
    static const char want[] = "#      Lines to look at: 400 in part 2, 800 in part 4\n";
    (void)fill_many(FAR);
    for (uint32_t part = 0; part < 5u; part++) {
        const char *text = shown(part, PAGE_WIDTH, PAGE_BYTES, PAGE_LINES);
        CHECK(test, got.parts == 5u && got.rows <= PAGE_LINES && strncmp(text, want, sizeof want - 1u) == 0);
        CHECK(test, (strstr(text, "\n+  400 /srv/400\n") != NULL) == (part == 1u));
        CHECK(test, (strstr(text, "\n+  800 /srv/800\n") != NULL) == (part == 3u));
    }
    CHECK_EQ_STR(test, shown(5, PAGE_WIDTH, PAGE_BYTES, PAGE_LINES), "");
    CHECK(test, strstr(shown(0, PAGE_WIDTH, TEXT_MAX, TEXT_MAX), "Lines to look at") == NULL && got.parts == 1u);
}

static void t_more_places_than_named_are_said(ctest_t *test) {
    (void)fill_many(NEAR);
    CHECK(test, strncmp(shown(4, PAGE_WIDTH, PAGE_BYTES, PAGE_LINES),
                        "#      Lines to look at: 100 in part 1, 200 in part 1, 300 in part 2,\n"
                        "#      400 in part 2, 500 in part 3, 600 in part 3, and more\n+", 132u) == 0);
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
            {"a_mark_and_its_text_look_different", t_a_mark_and_its_text_look_different},
            {"a_space_at_the_end_is_seen", t_a_space_at_the_end_is_seen},
            {"a_key_or_a_path_is_shown_and_pointed_at", t_a_key_or_a_path_is_shown_and_pointed_at},
            {"a_short_word_after_a_slash_is_no_path", t_a_short_word_after_a_slash_is_no_path},
            {"only_the_first_places_are_named", t_only_the_first_places_are_named},
            {"a_long_line_keeps_its_mark", t_a_long_line_keeps_its_mark},
            {"the_parts_together_are_the_whole", t_the_parts_together_are_the_whole},
            {"the_bytes_end_a_part_too", t_the_bytes_end_a_part_too},
            {"the_number_is_the_line_of_the_patch", t_the_number_is_the_line_of_the_patch},
            {"a_thousand_short_lines_are_whole", t_a_thousand_short_lines_are_whole},
            {"a_place_has_its_part", t_a_place_has_its_part},
            {"more_places_than_named_are_said", t_more_places_than_named_are_said},
            {"nothing_to_show_has_no_part", t_nothing_to_show_has_no_part})
