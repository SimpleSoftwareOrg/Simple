#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/tests/textdiff_kit.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { ROOM = 2048, HALF = 1024 };

typedef struct example {
    uint32_t around;
    const char *old_text;
    const char *new_text;
    const char *hunks;
} example;

static char g_room[ROOM];

static core_str_t write_diff(const textdiff_ask *ask, textdiff_answer *answer) {
    core_buf_t into;
    (void)core_buf_init(&into, g_room, sizeof g_room);
    *answer = textdiff_kit_write(ask, &into);
    return core_buf_str(&into);
}

static void check_example(ctest_t *test, const example *now) {
    static const char names[] = "--- a/old\n+++ b/new\n";
    textdiff_ask ask = textdiff_kit_ask(core_str_from_cstr(now->old_text), core_str_from_cstr(now->new_text));
    textdiff_answer answer;
    core_str_t written;
    ask.around = now->around;
    written = write_diff(&ask, &answer);
    CHECK_EQ_U64(test, answer, TEXTDIFF_CHANGED);
    CHECK(test, core_str_starts_with(written, core_str_from_cstr(names)));
    CHECK_EQ_STR(test, g_room + (written.len < strlen(names) ? 0 : strlen(names)), now->hunks);
}

static void check_nothing(ctest_t *test, const textdiff_ask *ask, textdiff_answer wanted) {
    textdiff_answer answer;
    core_str_t written = write_diff(ask, &answer);
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_U64(test, written.len, 0);
    CHECK_EQ_U64(test, textdiff_kit_counts().added, 0);
    CHECK_EQ_U64(test, textdiff_kit_counts().removed, 0);
}

static void t_a_missing_last_newline_is_said(ctest_t *test) {
    static const example examples[] = {
        {3, "", "a", "@@ -0,0 +1 @@\n+a\n\\ No newline at end of file\n"},
        {3, "a", "", "@@ -1 +0,0 @@\n-a\n\\ No newline at end of file\n"},
        {3, "a\n", "a", "@@ -1 +1 @@\n-a\n+a\n\\ No newline at end of file\n"},
        {3, "a\nb", "c\nb", "@@ -1,2 +1,2 @@\n-a\n+c\n b\n\\ No newline at end of file\n"},
    };
    for (size_t index = 0; index < sizeof examples / sizeof examples[0]; index++) check_example(test, &examples[index]);
}

static void t_the_lines_around_can_be_set(ctest_t *test) {
    static const char eight[] = "1\n2\n3\n4\n5\n6\n7\n8\n";
    static const char nine[] = "1\n2\n3\n4\n5\n6\n7\n8\n9\n";
    static const char nine_changed[] = "1\n2\nc\n4\n5\n6\n7\n8\n9\n";
    static const char nine_written[] = "@@ -1,9 +1,9 @@\n 1\n 2\n-3\n+c\n 4\n 5\n 6\n 7\n 8\n 9\n";
    static const example examples[] = {
        {0, "a\nb\nc\n", "a\nc\n", "@@ -2 +1,0 @@ a\n-b\n"},
        {0, "a\nc\n", "a\nb\nc\n", "@@ -1,0 +2 @@ a\n+b\n"},
        {0, "a\nc\n", "b\na\nc\n", "@@ -0,0 +1 @@\n+b\n"},
        {1, eight, "1\n2\nc\n4\n5\nf\n7\n8\n", "@@ -2,6 +2,6 @@\n 2\n-3\n+c\n 4\n 5\n-6\n+f\n 7\n"},
        {1, eight, "1\n2\nc\n4\n5\n6\ng\n8\n", "@@ -2,3 +2,3 @@\n 2\n-3\n+c\n 4\n@@ -6,3 +6,3 @@\n 6\n-7\n+g\n 8\n"},
        {100, nine, nine_changed, nine_written},
        {UINT32_MAX, nine, nine_changed, nine_written},
        {UINT32_MAX / 2u + 1u, eight, "1\n2\nc\n4\n5\nf\n7\n8\n", "@@ -1,8 +1,8 @@\n 1\n 2\n-3\n+c\n 4\n 5\n-6\n+f\n 7\n 8\n"},
    };
    for (size_t index = 0; index < sizeof examples / sizeof examples[0]; index++) check_example(test, &examples[index]);
}

static void t_groups_stand_where_git_puts_them(ctest_t *test) {
    static const example examples[] = {
        {3, "a\nb\nb\n", "b\n\n", "@@ -1,3 +1,2 @@\n-a\n-b\n b\n+\n"},
        {3, "}\n}\n\n", "\n\n", "@@ -1,3 +1,2 @@\n-}\n-}\n+\n \n"},
        {3, "\n\nb\n", "b\n\n", "@@ -1,3 +1,2 @@\n-\n-\n b\n+\n"},
    };
    for (size_t index = 0; index < sizeof examples / sizeof examples[0]; index++) check_example(test, &examples[index]);
}

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_letters(core_buf_t *into, uint32_t count) {
    put(into, "a");
    for (uint32_t index = 0; index < count; index++) put(into, "\xD0\xB4");
}

static void t_a_heading_ends_between_letters(ctest_t *test) {
    static char rooms[3][HALF];
    core_buf_t old_text;
    core_buf_t new_text;
    core_buf_t hunks;
    (void)core_buf_init(&old_text, rooms[0], HALF);
    (void)core_buf_init(&new_text, rooms[1], HALF);
    (void)core_buf_init(&hunks, rooms[2], HALF);
    put_letters(&old_text, 50);
    put_letters(&new_text, 50);
    put(&old_text, "\n x\n x\n x\n x\n x\n");
    put(&new_text, "\n x\n x\n x\n x\n y\n");
    put(&hunks, "@@ -3,4 +3,4 @@ ");
    put_letters(&hunks, 39);
    put(&hunks, "\n  x\n  x\n  x\n- x\n+ y\n");
    check_example(test, &(example){3, core_buf_cstr(&old_text), core_buf_cstr(&new_text), core_buf_cstr(&hunks)});
}

static void check_first_letter(ctest_t *test, char first, const char *heading) {
    char old_text[] = "?h \t\n 1\n 2\n";
    char new_text[] = "?h \t\n 1\n 3\n";
    char hunks[64];
    core_buf_t into;
    old_text[0] = first;
    new_text[0] = first;
    (void)core_buf_init(&into, hunks, sizeof hunks);
    put(&into, "@@ -3 +3 @@");
    put(&into, heading);
    put(&into, "\n- 2\n+ 3\n");
    check_example(test, &(example){0, old_text, new_text, hunks});
}

static void t_a_heading_begins_with_a_letter(ctest_t *test) {
    static const char others[] = "@[`{09 #\xD0";
    check_first_letter(test, 'A', " Ah");
    check_first_letter(test, 'Z', " Zh");
    check_first_letter(test, 'a', " ah");
    check_first_letter(test, 'z', " zh");
    check_first_letter(test, '_', " _h");
    check_first_letter(test, '$', " $h");
    for (size_t index = 0; others[index] != '\0'; index++) check_first_letter(test, others[index], "");
}

static void t_a_heading_ends_before_cr_lf(ctest_t *test) {
    check_example(test, &(example){0, "ah\r\n 1\n 2\n", "ah\r\n 1\n 3\n", "@@ -3 +3 @@ ah\n- 2\n+ 3\n"});
}

static void t_equal_texts_give_nothing(ctest_t *test) {
    static const core_str_t texts[] = {{"a\n", 2}, {"", 0}, {NULL, 0}, {"a\0", 2}};
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        textdiff_ask ask = textdiff_kit_ask(texts[index], texts[index]);
        check_nothing(test, &ask, TEXTDIFF_SAME);
    }
}

static void check_binary(ctest_t *test, core_str_t old_text, core_str_t new_text, const char *wanted) {
    textdiff_ask ask = textdiff_kit_ask(old_text, new_text);
    textdiff_answer answer;
    (void)write_diff(&ask, &answer);
    CHECK_EQ_U64(test, answer, TEXTDIFF_BINARY);
    CHECK_EQ_STR(test, g_room, wanted);
    CHECK_EQ_U64(test, textdiff_kit_counts().added, 0);
    CHECK_EQ_U64(test, textdiff_kit_counts().removed, 0);
}

static void t_a_zero_byte_is_binary(ctest_t *test) {
    core_str_t with_zero = {"a\0", 2};
    check_binary(test, with_zero, core_str_from_cstr("bcd"), "binary, 2 bytes to 3 bytes\n");
    check_binary(test, core_str_from_cstr("bcd"), with_zero, "binary, 3 bytes to 2 bytes\n");
    check_binary(test, (core_str_t){NULL, 0}, with_zero, "binary, 0 bytes to 2 bytes\n");
}

static void t_a_name_with_a_newline_is_refused(ctest_t *test) {
    static const core_str_t names[] = {{NULL, 0}, {"a\nb", 3}, {"a\0b", 3}};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        textdiff_ask ask = textdiff_kit_ask(core_str_from_cstr("a\n"), core_str_from_cstr("b\n"));
        textdiff_ask other = ask;
        ask.old_name = names[index];
        other.new_name = names[index];
        check_nothing(test, &ask, TEXTDIFF_BAD_NAME);
        check_nothing(test, &other, TEXTDIFF_BAD_NAME);
    }
}

static void check_counts(ctest_t *test, const textdiff *diff) {
    CHECK_EQ_U64(test, textdiff_stat(diff).added, 1);
    CHECK_EQ_U64(test, textdiff_stat(diff).removed, 3);
}

static void t_only_the_lines_are_counted(ctest_t *test) {
    static textdiff diff;
    textdiff_ask ask = textdiff_kit_ask(core_str_from_cstr("1\n2\n3\n4\n5\n6\n7\n8\n"), core_str_from_cstr("1\n2\nc\n4\n5\n8\n"));
    core_str_t piece;
    CHECK_EQ_U64(test, textdiff_begin(&diff, &ask), TEXTDIFF_CHANGED);
    check_counts(test, &diff);
    while (textdiff_next(&diff, &piece)) CHECK(test, piece.len != 0);
    check_counts(test, &diff);
}

CTEST_SUITE("textdiff",
            {"a_missing_last_newline_is_said", t_a_missing_last_newline_is_said},
            {"the_lines_around_can_be_set", t_the_lines_around_can_be_set},
            {"groups_stand_where_git_puts_them", t_groups_stand_where_git_puts_them},
            {"a_heading_ends_between_letters", t_a_heading_ends_between_letters},
            {"a_heading_begins_with_a_letter", t_a_heading_begins_with_a_letter},
            {"a_heading_ends_before_cr_lf", t_a_heading_ends_before_cr_lf},
            {"equal_texts_give_nothing", t_equal_texts_give_nothing}, {"a_zero_byte_is_binary", t_a_zero_byte_is_binary},
            {"a_name_with_a_newline_is_refused", t_a_name_with_a_newline_is_refused},
            {"only_the_lines_are_counted", t_only_the_lines_are_counted})
