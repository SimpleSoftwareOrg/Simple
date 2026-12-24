#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/screensheet.h"

enum { CLUB_MAX = 1024, WIDE_MAX = 4096 };

static const char *const FULL_SHEET = "title Friday at the desk\n"
                                      "order tonight my_shifts restock coming\n"
                                      "closed links notes\n"
                                      "added restock restock_2\n"
                                      "set coming rows 8\n"
                                      "set coming show all\n"
                                      "set restock rows 3\n"
                                      "size coming third\n"
                                      "size restock half";

static screensheet g_sheet;
static char g_room[1024];
static char g_out[2 * WIDE_MAX];

static bool text_reads(const char *text, size_t sheet_max) {
    (void)core_buf_init(&g_sheet.kept, g_room, sizeof g_room);
    return screensheet_read(&g_sheet, core_str_from_cstr(text), sheet_max);
}

static bool text_comes_back(const char *text, size_t sheet_max) {
    core_buf_t written;
    if (!text_reads(text, sheet_max) || !core_buf_init(&written, g_out, sizeof g_out)) return false;
    return screensheet_write(&g_sheet, sheet_max, &written) && core_str_eq(core_buf_str(&written), core_str_from_cstr(text));
}

static void t_what_is_written_is_what_was_read(ctest_t *test) {
    static const char *const good[] = {"", "title A", "order a", "closed a", "added a", "set a key value.1_-B", "size a full", "size a half"};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) CHECK(test, text_comes_back(good[index], CLUB_MAX));
    CHECK(test, text_comes_back(FULL_SHEET, CLUB_MAX));
    CHECK_EQ_U64(test, g_sheet.order_count, 4);
    CHECK_EQ_U64(test, g_sheet.added_count, 2);
    CHECK_EQ_U64(test, g_sheet.set_count, 3);
    CHECK_EQ_U64(test, g_sheet.sizes[0].width, SCREENSHEET_THIRD);
    CHECK_EQ_U64(test, g_sheet.sizes[1].width, SCREENSHEET_HALF);
}

static void t_lines_in_another_order_are_not_a_sheet(ctest_t *test) {
    static const char *const bad[] = {"order a\ntitle A", "closed a\norder a", "added a\nclosed a", "set a k v\nadded a", "size a full\nset a k v",
                                      "title A\ntitle B", "order a\norder b", "closed a\nclosed b", "added a\nadded b"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !text_reads(bad[index], CLUB_MAX));
}

static void t_a_name_stands_once_and_sorted_lists_are_sorted(ctest_t *test) {
    static const char *const bad[] = {"order a a", "order a b a", "closed a a", "added a a", "closed b a", "added ab a",
                                      "set b k v\nset a k v", "set a k v\nset a k w", "set a l v\nset a k v", "size a full\nsize a half",
                                      "size b full\nsize a full"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !text_reads(bad[index], CLUB_MAX));
    CHECK(test, text_reads("order b a", CLUB_MAX));
    CHECK(test, text_reads("closed a ab", CLUB_MAX));
}

static void t_a_known_line_is_read_strictly(ctest_t *test) {
    static const char *const bad[] = {"title", "title ", "title  A", "order", "order ", "order a ", "order a  b", " order a", "order A", "order a__b",
                                      "set a k", "set a k v w", "set a k standard", "set . order standard", "size a", "size a standard",
                                      "size a wide", "size a full half", "order a\n", "order a\n\nclosed a", "order a\r"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !text_reads(bad[index], CLUB_MAX));
    CHECK(test, !text_reads("order a a", CLUB_MAX));
    CHECK_EQ_U64(test, g_sheet.order_count, 0);
}

static size_t counted_line(char *text, const char *word, size_t count) {
    size_t used = strlen(word);
    memcpy(text, word, used);
    for (size_t index = 0; index < count; index++) used += (size_t)snprintf(text + used, 8, " n%02zu", index);
    return used;
}

static void t_the_counts_of_the_lists_are_bounded(ctest_t *test) {
    static char text[512];
    text[counted_line(text, "order", 40)] = '\0';
    CHECK(test, text_comes_back(text, CLUB_MAX));
    text[counted_line(text, "order", 41)] = '\0';
    CHECK(test, !text_reads(text, CLUB_MAX));
    text[counted_line(text, "added", 12)] = '\0';
    CHECK(test, text_comes_back(text, CLUB_MAX));
    text[counted_line(text, "added", 13)] = '\0';
    CHECK(test, !text_reads(text, CLUB_MAX));
    text[counted_line(text, "closed", 40)] = '\0';
    CHECK(test, text_comes_back(text, CLUB_MAX));
    text[counted_line(text, "closed", 41)] = '\0';
    CHECK(test, !text_reads(text, CLUB_MAX));
}

static void many_sets(char *text, size_t count) {
    size_t used = 0;
    for (size_t index = 0; index < count; index++) used += (size_t)snprintf(text + used, 24, "%sset b%02zu k v", index ? "\n" : "", index);
}

static void t_32_settings_fit_and_33_do_not(ctest_t *test) {
    static char text[1024];
    many_sets(text, 32);
    CHECK(test, text_comes_back(text, CLUB_MAX));
    many_sets(text, 33);
    CHECK(test, !text_reads(text, CLUB_MAX));
}

static void many_sizes(char *text, size_t count) {
    size_t used = 0;
    for (size_t index = 0; index < count; index++) used += (size_t)snprintf(text + used, 24, "%ssize b%02zu full", index ? "\n" : "", index);
}

static void t_12_widths_fit_and_13_do_not(ctest_t *test) {
    static char text[512];
    many_sizes(text, 12);
    CHECK(test, text_comes_back(text, CLUB_MAX));
    many_sizes(text, 13);
    CHECK(test, !text_reads(text, CLUB_MAX));
}

static void long_sheet(char *text, size_t bytes) {
    memset(text, 'x', bytes);
    memcpy(text, "later ", 6);
    text[bytes] = '\0';
}

static void t_a_sheet_of_1024_bytes_passes_and_1025_does_not(ctest_t *test) {
    static char text[WIDE_MAX + 2];
    long_sheet(text, 1000);
    CHECK(test, text_comes_back(text, CLUB_MAX));
    long_sheet(text, 1024);
    CHECK(test, !text_reads(text, 1023));
    CHECK(test, text_reads(text, CLUB_MAX));
    long_sheet(text, 1025);
    CHECK(test, !text_reads(text, CLUB_MAX));
}

static void t_the_room_of_4096_is_handed_in(ctest_t *test) {
    static char text[WIDE_MAX + 2];
    long_sheet(text, 4096);
    CHECK(test, !text_reads(text, CLUB_MAX));
    CHECK(test, text_reads(text, WIDE_MAX));
    long_sheet(text, 4097);
    CHECK(test, !text_reads(text, WIDE_MAX));
}

static void t_a_sheet_over_the_limit_is_not_written(ctest_t *test) {
    core_buf_t written;
    CHECK(test, text_reads("order alpha beta", CLUB_MAX));
    CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
    core_buf_put_str(&written, core_str_from_cstr(">"));
    CHECK(test, !screensheet_write(&g_sheet, 15, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 1);
    CHECK(test, screensheet_write(&g_sheet, 16, &written));
    CHECK(test, core_str_eq(core_buf_str(&written), core_str_from_cstr(">order alpha beta")));
}

static void t_a_sheet_that_would_not_read_back_is_not_written(ctest_t *test) {
    core_buf_t written;
    CHECK(test, text_reads("closed a b", CLUB_MAX));
    CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
    memcpy(g_sheet.closed[0].text, "c", 1);
    CHECK(test, !screensheet_write(&g_sheet, CLUB_MAX, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
}

static void t_a_hidden_sign_in_the_title_is_not_written(ctest_t *test) {
    core_buf_t written;
    CHECK(test, text_reads("title Abcd", CLUB_MAX));
    CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
    memcpy(g_sheet.title, "a\xe2\x80\xae", 4);
    CHECK(test, !screensheet_write(&g_sheet, CLUB_MAX, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
}

static void t_the_longest_sheet_is_at_most_65535(ctest_t *test) {
    core_buf_t written;
    CHECK(test, !text_reads("order a", 65536));
    CHECK(test, text_reads("order a", 65535));
    CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
    CHECK(test, !screensheet_write(&g_sheet, 65536, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
    CHECK(test, screensheet_write(&g_sheet, 65535, &written));
}

CTEST_SUITE("screensheet_text",
    { "what_is_written_is_what_was_read", t_what_is_written_is_what_was_read },
    { "lines_in_another_order_are_not_a_sheet", t_lines_in_another_order_are_not_a_sheet },
    { "a_name_stands_once_and_sorted_lists_are_sorted", t_a_name_stands_once_and_sorted_lists_are_sorted },
    { "a_known_line_is_read_strictly", t_a_known_line_is_read_strictly },
    { "the_counts_of_the_lists_are_bounded", t_the_counts_of_the_lists_are_bounded },
    { "12_widths_fit_and_13_do_not", t_12_widths_fit_and_13_do_not },
    { "a_hidden_sign_in_the_title_is_not_written", t_a_hidden_sign_in_the_title_is_not_written },
    { "the_longest_sheet_is_at_most_65535", t_the_longest_sheet_is_at_most_65535 },
    { "32_settings_fit_and_33_do_not", t_32_settings_fit_and_33_do_not },
    { "a_sheet_of_1024_bytes_passes_and_1025_does_not", t_a_sheet_of_1024_bytes_passes_and_1025_does_not },
    { "the_room_of_4096_is_handed_in", t_the_room_of_4096_is_handed_in },
    { "a_sheet_over_the_limit_is_not_written", t_a_sheet_over_the_limit_is_not_written },
    { "a_sheet_that_would_not_read_back_is_not_written", t_a_sheet_that_would_not_read_back_is_not_written })
