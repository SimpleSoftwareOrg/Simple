#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/screenline/screenline.h"

static const screenline_limits club_lines = {96, 16, 1552, 0};

static const char *const forms[] = {
    "move coming top .",      "move coming bottom links",    "add restock_2",          "add restock top coming",
    "add restock bottom .",   "close links",                 "set coming rows 10",     "set coming rows standard",
    "set . order standard",   "size coming half",            "size coming standard",   "title Friday at the bar",
    "new my_friday Friday",   "drop",                        "undo",                   "standard",
    "adopt 12",               "from stock.list_items",       "with category 12",       "columns name price",
    "rows 10",                "sort price up",               "only category 12",       "only price under 5",
};

static bool written_equal(const char *text) {
    screenline line;
    char place[128];
    core_buf_t written;
    if (screenline_read(&club_lines, core_str_from_cstr(text), &line) != 0) return false;
    if (!core_buf_init(&written, place, sizeof place) || !screenline_write(&club_lines, &line, &written)) return false;
    return core_str_eq(core_buf_str(&written), core_str_from_cstr(text));
}

static void t_every_form_is_written_with_equal_bytes(ctest_t *test) {
    for (size_t index = 0; index < sizeof forms / sizeof forms[0]; index++) CHECK(test, written_equal(forms[index]));
}

static bool sline_refused(const screenline *line) {
    static char place[128];
    core_buf_t written;
    if (!core_buf_init(&written, place, sizeof place)) return false;
    core_buf_put_char(&written, '>');
    bool wrote = screenline_write(&club_lines, line, &written);
    return !wrote && core_str_eq(core_buf_str(&written), core_str_from_cstr(">"));
}

static void t_a_line_that_would_not_read_back_is_not_written(ctest_t *test) {
    static screenline lines[6];
    core_str_t block = core_str_from_cstr("coming");
    lines[1] = (screenline){.word = SCREENLINE_CLOSE, .name = block, .target = block};
    lines[2] = (screenline){.word = SCREENLINE_ROWS};
    lines[3] = (screenline){.word = SCREENLINE_CLOSE, .name = core_str_from_cstr("a b")};
    lines[4] = (screenline){.word = SCREENLINE_MOVE, .name = block, .side = SCREENLINE_TOP};
    lines[5] = (screenline){.word = 99};
    for (size_t index = 0; index < 6; index++) CHECK(test, sline_refused(&lines[index]));
}

static void t_a_full_buffer_refuses_and_keeps_what_it_had(ctest_t *test) {
    screenline line = {.word = SCREENLINE_CLOSE, .name = core_str_from_cstr("coming")};
    char place[16];
    core_buf_t written;
    CHECK(test, core_buf_init(&written, place, 13));
    CHECK(test, screenline_write(&club_lines, &line, &written));
    CHECK(test, core_buf_init(&written, place, 12));
    CHECK(test, !screenline_write(&club_lines, &line, &written));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
}

static void t_a_line_over_the_limit_is_not_written(ctest_t *test) {
    static const screenline_limits short_lines = {11, 16, 1552, 0};
    static const screenline_limits exact_lines = {12, 16, 1552, 0};
    screenline line = {.word = SCREENLINE_CLOSE, .name = core_str_from_cstr("coming")};
    char place[32];
    core_buf_t written;
    CHECK(test, core_buf_init(&written, place, sizeof place));
    CHECK(test, !screenline_write(&short_lines, &line, &written));
    CHECK(test, screenline_write(&exact_lines, &line, &written));
}

CTEST_SUITE("screenline_write",
    { "every_form_is_written_with_equal_bytes", t_every_form_is_written_with_equal_bytes },
    { "a_line_that_would_not_read_back_is_not_written", t_a_line_that_would_not_read_back_is_not_written },
    { "a_full_buffer_refuses_and_keeps_what_it_had", t_a_full_buffer_refuses_and_keeps_what_it_had },
    { "a_line_over_the_limit_is_not_written", t_a_line_over_the_limit_is_not_written })
