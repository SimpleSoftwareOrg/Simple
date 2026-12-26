#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/page_rows/page_rows.h"

enum { ROOM_BYTES = 512, WIDTH = 24, BYTES = 200, ROWS = 4 };

static char room[ROOM_BYTES];
static core_buf_t into;
static page_ask ask;

static page_rows open_pen(uint32_t part) {
    ask = (page_ask){.part = part, .width = WIDTH, .bytes = BYTES, .rows = ROWS};
    (void)core_buf_init(&into, room, sizeof room);
    return (page_rows){.into = &into, .ask = &ask};
}

static void check_row(ctest_t *test, const char *text, const char *whole, const char *quoted) {
    page_rows pen = open_pen(0);
    page_rows_put(&pen, PAGE_ROWS_THEIRS, core_str_from_cstr(text));
    CHECK_EQ_STR(test, core_buf_cstr(&into), whole);
    pen = open_pen(0);
    page_rows_quote(&pen, PAGE_ROWS_THEIRS, core_str_from_cstr(text));
    CHECK_EQ_STR(test, core_buf_cstr(&into), quoted);
}

static void t_only_a_quote_has_stars(ctest_t *test) {
    check_row(test, "TOKEN=abc", " TOKEN=abc\n", " TOKEN=***\n");
    check_row(test, "see /srv/x", " see /srv/x\n", " see ******\n");
    check_row(test, "fine", " fine\n", " fine\n");
}

static void t_an_unseen_letter_is_named_once(ctest_t *test) {
    check_row(test, "a\xE2\x80\xAE" "b", " a<U+202E>b\n", " a<U+202E>b\n");
    check_row(test, "a\tb ", " a<tab>b<U+0020>\n", " a<tab>b<U+0020>\n");
    check_row(test, "<tab>\xFF", " <U+003C>tab><0xFF>\n", " <U+003C>tab><0xFF>\n");
}

static void t_a_long_row_goes_on(ctest_t *test) {
    check_row(test, "abcdefghijklmnopqrstuvwxyz", " abcdefghijklmnopqrstuvw\n \xE2\x80\xA6xyz\n", " abcdefghijklmnopqrstuvw\n \xE2\x80\xA6xyz\n");
}

static void t_the_places_are_counted(ctest_t *test) {
    page_rows pen = open_pen(1);
    page_got got;
    page_rows_quote(&pen, PAGE_ROWS_THEIRS, core_str_from_cstr("KEY=abc and KEY=def"));
    CHECK_EQ_U64(test, pen.got.marked, 2u);
    for (uint32_t line = 1; line <= PAGE_ROWS_LINES_MAX + 1u; line++) page_rows_mark(&pen, line);
    got = page_rows_end(&pen);
    CHECK_EQ_U64(test, got.marked, PAGE_ROWS_LINES_MAX + 3u);
    CHECK(test, got.lines[2] == 1u && got.lines[PAGE_ROWS_LINES_MAX - 1u] == PAGE_ROWS_LINES_MAX - 2u);
}

static void t_rows_fall_into_parts(ctest_t *test) {
    page_rows pen = open_pen(1);
    page_got got;
    for (uint32_t row = 0; row < ROWS + 1u; row++) page_rows_put(&pen, PAGE_ROWS_OURS, core_str_from_cstr("row"));
    got = page_rows_end(&pen);
    CHECK(test, got.parts == 2u && got.rows == 1u);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "# row\n");
    ask.width = PAGE_ROWS_WIDTH_MIN - 1u;
    CHECK(test, !page_rows_ask_ok(&ask));
}

static void t_what_looks_like_a_secret_is_telling(ctest_t *test) {
    CHECK(test, page_rows_telling(core_str_from_cstr("cat /srv/x")) && page_rows_telling(core_str_from_cstr("HOME=/srv")));
    CHECK(test, !page_rows_telling(core_str_from_cstr("GET /rows")) && !page_rows_telling(core_str_from_cstr("fine")));
}

static void t_a_key_that_is_one_word_after_a_slash_is_telling(ctest_t *test) {
    CHECK(test, page_rows_telling(core_str_from_cstr("see /TOKEN=abc123456")));
    CHECK(test, page_rows_telling(core_str_from_cstr("see /ghp_madeup000000000000")));
    CHECK(test, !page_rows_telling(core_str_from_cstr("/rows /issues-12 /v2")));
}

CTEST_SUITE("page_rows", {"only_a_quote_has_stars", t_only_a_quote_has_stars}, {"an_unseen_letter_is_named_once", t_an_unseen_letter_is_named_once},
            {"a_long_row_goes_on", t_a_long_row_goes_on}, {"the_places_are_counted", t_the_places_are_counted},
            {"rows_fall_into_parts", t_rows_fall_into_parts}, {"what_looks_like_a_secret_is_telling", t_what_looks_like_a_secret_is_telling},
            {"a_key_that_is_one_word_after_a_slash_is_telling", t_a_key_that_is_one_word_after_a_slash_is_telling})
