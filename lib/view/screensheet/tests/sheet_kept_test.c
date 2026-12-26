#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/screensheet.h"

enum { CLUB_MAX = 1024, LAYOUT_BYTES = 647 };

static screensheet g_sheet;
static char g_room[CLUB_MAX];
static char g_out[2 * CLUB_MAX];
static char g_line[LAYOUT_BYTES + 1];

static bool read_in_room(const char *text, size_t room) {
    (void)core_buf_init(&g_sheet.kept, g_room, room + 1);
    return screensheet_read(&g_sheet, core_str_from_cstr(text), CLUB_MAX);
}

static bool written_is(const char *wanted) {
    core_buf_t written;
    if (!core_buf_init(&written, g_out, sizeof g_out) || !screensheet_write(&g_sheet, CLUB_MAX, &written)) return false;
    return core_str_eq(core_buf_str(&written), core_str_from_cstr(wanted));
}

static void t_unknown_lines_survive_and_stand_at_the_end(ctest_t *test) {
    CHECK(test, read_in_room("glow a\ntitle A\nlayout x | y\norder a\nnewword", 100));
    CHECK_EQ_U64(test, g_sheet.kept_over, 0);
    CHECK_EQ_U64(test, g_sheet.kept_bytes, strlen("glow a\nlayout x | y\nnewword"));
    CHECK(test, written_is("title A\norder a\nglow a\nlayout x | y\nnewword"));
    CHECK(test, read_in_room("title A\norder a\nglow a\nlayout x | y\nnewword", 100));
    CHECK(test, written_is("title A\norder a\nglow a\nlayout x | y\nnewword"));
}

static void t_only_the_six_words_are_known(ctest_t *test) {
    CHECK(test, read_in_room("orders a\nOrder a\nsize_ a b\nset\tx", 100));
    CHECK(test, written_is("orders a\nOrder a\nsize_ a b\nset\tx"));
}

static const char *layout_line(void) {
    memset(g_line, 'x', LAYOUT_BYTES);
    memcpy(g_line, "layout ", 7);
    g_line[LAYOUT_BYTES] = '\0';
    return g_line;
}

static void t_a_line_of_647_is_kept_in_a_room_of_647(ctest_t *test) {
    CHECK(test, read_in_room(layout_line(), 647));
    CHECK_EQ_U64(test, g_sheet.kept_over, 0);
    CHECK_EQ_U64(test, g_sheet.kept_bytes, 647);
    CHECK(test, written_is(layout_line()));
}

static void t_in_a_room_of_646_the_sheet_is_shown_and_marked(ctest_t *test) {
    static char text[LAYOUT_BYTES + 32];
    memcpy(text, "order a b\n", 10);
    memcpy(text + 10, layout_line(), LAYOUT_BYTES + 1);
    CHECK(test, read_in_room(text, 646));
    CHECK_EQ_U64(test, g_sheet.kept_over, 1);
    CHECK_EQ_U64(test, g_sheet.kept_bytes, 0);
    CHECK_EQ_U64(test, g_sheet.order_count, 2);
    core_buf_t written;
    CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
    CHECK(test, !screensheet_write(&g_sheet, CLUB_MAX, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
}

static void t_a_line_after_a_full_room_is_not_kept(ctest_t *test) {
    CHECK(test, read_in_room("abcdefgh\ni", 4));
    CHECK_EQ_U64(test, g_sheet.kept_over, 1);
    CHECK_EQ_U64(test, g_sheet.kept_bytes, 0);
    CHECK(test, read_in_room("ab", 4));
    CHECK_EQ_U64(test, g_sheet.kept_over, 0);
    CHECK(test, written_is("ab"));
}

static void t_an_unreadable_sheet_leaves_nothing_kept(ctest_t *test) {
    CHECK(test, !read_in_room("later\norder a a", 100));
    CHECK_EQ_U64(test, core_buf_len(&g_sheet.kept), 0);
    CHECK(test, read_in_room("", 0));
    CHECK(test, written_is(""));
}

static void t_a_kept_line_with_a_known_word_is_not_written(ctest_t *test) {
    core_buf_t written;
    CHECK(test, read_in_room("", 100));
    core_buf_put_str(&g_sheet.kept, core_str_from_cstr("order a"));
    CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
    CHECK(test, !screensheet_write(&g_sheet, CLUB_MAX, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
}

static void t_a_kept_room_with_an_empty_or_indented_line_is_not_written(ctest_t *test) {
    static const char *const bad[] = {"later\n\nlater", " later"};
    core_buf_t written;
    for (size_t index = 0; index < 2; index++) {
        CHECK(test, read_in_room("", 100));
        core_buf_put_str(&g_sheet.kept, core_str_from_cstr(bad[index]));
        CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
        CHECK(test, !screensheet_write(&g_sheet, CLUB_MAX, &written));
    }
}

CTEST_SUITE("screensheet_kept",
    { "unknown_lines_survive_and_stand_at_the_end", t_unknown_lines_survive_and_stand_at_the_end },
    { "only_the_six_words_are_known", t_only_the_six_words_are_known },
    { "a_line_of_647_is_kept_in_a_room_of_647", t_a_line_of_647_is_kept_in_a_room_of_647 },
    { "in_a_room_of_646_the_sheet_is_shown_and_marked", t_in_a_room_of_646_the_sheet_is_shown_and_marked },
    { "a_kept_line_with_a_known_word_is_not_written", t_a_kept_line_with_a_known_word_is_not_written },
    { "a_kept_room_with_an_empty_or_indented_line_is_not_written", t_a_kept_room_with_an_empty_or_indented_line_is_not_written },
    { "a_line_after_a_full_room_is_not_kept", t_a_line_after_a_full_room_is_not_kept },
    { "an_unreadable_sheet_leaves_nothing_kept", t_an_unreadable_sheet_leaves_nothing_kept })
