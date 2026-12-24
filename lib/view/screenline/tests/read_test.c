#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenline/screenline.h"

static const screenline_limits club_lines = {96, 16, 1552, 0};

static uint16_t read_club(const char *text, screenline *line) {
    return screenline_read(&club_lines, core_str_from_cstr(text), line);
}

static bool field_is(core_str_t field, const char *wanted) {
    return core_str_eq(field, core_str_from_cstr(wanted));
}

static void t_move_has_a_block_a_side_and_a_target(ctest_t *test) {
    screenline line;
    CHECK_EQ_U64(test, read_club("move coming top .", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_MOVE);
    CHECK_EQ_U64(test, line.side, SCREENLINE_TOP);
    CHECK(test, field_is(line.name, "coming") && field_is(line.target, "."));
    CHECK_EQ_U64(test, read_club("move coming bottom links", &line), 0);
    CHECK_EQ_U64(test, line.side, SCREENLINE_BOTTOM);
    CHECK(test, field_is(line.target, "links"));
}

static void t_add_has_a_block_and_maybe_a_place(ctest_t *test) {
    screenline line;
    CHECK_EQ_U64(test, read_club("add restock_2", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_ADD);
    CHECK_EQ_U64(test, line.side, SCREENLINE_NOWHERE);
    CHECK(test, field_is(line.name, "restock_2"));
    CHECK_EQ_U64(test, read_club("add restock top coming", &line), 0);
    CHECK_EQ_U64(test, line.side, SCREENLINE_TOP);
    CHECK(test, field_is(line.target, "coming"));
}

static void t_close_set_and_size_name_the_block(ctest_t *test) {
    screenline line;
    CHECK_EQ_U64(test, read_club("close links", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_CLOSE);
    CHECK_EQ_U64(test, read_club("set coming rows 10", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_SET);
    CHECK(test, field_is(line.name, "coming") && field_is(line.key, "rows") && field_is(line.value, "10"));
    CHECK_EQ_U64(test, read_club("set . order standard", &line), 0);
    CHECK(test, field_is(line.name, "."));
    CHECK_EQ_U64(test, read_club("size coming half", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_SIZE);
    CHECK(test, field_is(line.value, "half"));
    CHECK_EQ_U64(test, read_club("size coming full", &line), 0);
    CHECK_EQ_U64(test, read_club("size coming third", &line), 0);
    CHECK_EQ_U64(test, read_club("size coming standard", &line), 0);
}

static void t_title_and_new_take_the_rest_as_words(ctest_t *test) {
    screenline line;
    CHECK_EQ_U64(test, read_club("title Friday at the bar", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_TITLE);
    CHECK(test, field_is(line.words, "Friday at the bar"));
    CHECK_EQ_U64(test, read_club("new my_friday Friday at the bar", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_NEW);
    CHECK(test, field_is(line.name, "my_friday") && field_is(line.words, "Friday at the bar"));
}

static void t_drop_undo_standard_and_adopt(ctest_t *test) {
    screenline line;
    CHECK_EQ_U64(test, read_club("drop", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_DROP);
    CHECK_EQ_U64(test, read_club("undo", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_UNDO);
    CHECK_EQ_U64(test, read_club("standard", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_STANDARD);
    CHECK_EQ_U64(test, read_club("adopt 4294967295", &line), 0);
    CHECK_EQ_U64(test, line.word, SCREENLINE_ADOPT);
    CHECK_EQ_U64(test, line.number, 4294967295U);
}

static void t_the_lines_of_a_list_are_read(ctest_t *test) {
    screenline line;
    CHECK_EQ_U64(test, read_club("from stock.list_items", &line), 0);
    CHECK(test, field_is(line.name, "stock.list_items"));
    CHECK_EQ_U64(test, read_club("with category 12", &line), 0);
    CHECK(test, field_is(line.key, "category") && field_is(line.value, "12"));
    CHECK_EQ_U64(test, read_club("columns name price", &line), 0);
    CHECK(test, field_is(line.words, "name price"));
    CHECK_EQ_U64(test, read_club("rows 10", &line), 0);
    CHECK_EQ_U64(test, line.number, 10);
    CHECK_EQ_U64(test, read_club("sort price up", &line), 0);
    CHECK_EQ_U64(test, read_club("sort price down", &line), 0);
    CHECK_EQ_U64(test, read_club("only price under 5", &line), 0);
    CHECK(test, field_is(line.key, "price") && field_is(line.value, "under 5"));
}

static void t_a_line_of_another_form_gives_reason_1(ctest_t *test) {
    static const char *const bad[] = {"", " close a", "close a ", "close  a", "close\ta", "close a\r", "close", "close A",
                                      "close a b", "move a", "move a top", "move a left b", "move a top A", "add", "add a top",
                                      "add a b c", "set a", "set a k", "set a k v w", "set . order x", "set . rows 3",
                                      "set a K v", "set a k v=1", "size a", "size a wide", "title", "new", "new my_a",
                                      "new A Words", "drop x", "undo x", "standard x", "adopt", "adopt 0", "adopt 01",
                                      "adopt 4294967296", "adopt x", "from", "from a.", "from .a", "with a", "columns",
                                      "columns A", "rows 0", "sort a sideways", "only a", "only a b=1", "close a__b",
                                      "close 1a", "set a k \xc3\xa9"};
    screenline line;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK_EQ_U64(test, read_club(bad[index], &line), 1);
    CHECK_EQ_U64(test, line.word, 0);
}

static uint16_t columns_line(const screenline_limits *limits, size_t length) {
    static char text[700];
    screenline line;
    memcpy(text, "columns ", 8);
    for (size_t place = 8; place < length; place++) text[place] = (place % 2 == 0) ? 'a' : ' ';
    if (text[length - 1] == ' ') {
        text[length - 2] = 'a';
        text[length - 1] = 'a';
    }
    return screenline_read(limits, (core_str_t){text, length}, &line);
}

static void t_96_bytes_pass_and_97_not_and_640_under_other_limits(ctest_t *test) {
    static const screenline_limits long_lines = {640, 2, 1282, 0};
    CHECK_EQ_U64(test, columns_line(&club_lines, 96), 0);
    CHECK_EQ_U64(test, columns_line(&club_lines, 97), 1);
    CHECK_EQ_U64(test, columns_line(&long_lines, 97), 0);
    CHECK_EQ_U64(test, columns_line(&long_lines, 640), 0);
    CHECK_EQ_U64(test, columns_line(&long_lines, 641), 1);
}

static void t_a_limit_of_0_refuses_everything(ctest_t *test) {
    static const screenline_limits no_line = {0, 16, 1552, 0};
    static const screenline_limits no_lines = {96, 0, 1552, 0};
    static const screenline_limits no_text = {96, 16, 0, 0};
    screenline line;
    CHECK_EQ_U64(test, screenline_read(&no_line, core_str_from_cstr("undo"), &line), 1);
    CHECK_EQ_U64(test, screenline_read(&no_lines, core_str_from_cstr("undo"), &line), 4);
    CHECK_EQ_U64(test, screenline_read(&no_text, core_str_from_cstr("undo"), &line), 4);
}

static bool sline_next_is(core_str_t *rest, const char *wanted) {
    core_str_t line = {NULL, 0};
    return screenline_next(rest, &line) && field_is(line, wanted);
}

static void t_lines_are_given_one_by_one(ctest_t *test) {
    core_str_t rest = core_str_from_cstr("close a\nundo\n");
    core_str_t line = {NULL, 0};
    CHECK(test, sline_next_is(&rest, "close a"));
    CHECK(test, sline_next_is(&rest, "undo"));
    CHECK(test, sline_next_is(&rest, ""));
    CHECK(test, !screenline_next(&rest, &line));
    rest = core_str_from_cstr("undo");
    CHECK(test, sline_next_is(&rest, "undo"));
    CHECK(test, !screenline_next(&rest, &line));
}

CTEST_SUITE("screenline_read",
    { "move_has_a_block_a_side_and_a_target", t_move_has_a_block_a_side_and_a_target },
    { "add_has_a_block_and_maybe_a_place", t_add_has_a_block_and_maybe_a_place },
    { "close_set_and_size_name_the_block", t_close_set_and_size_name_the_block },
    { "title_and_new_take_the_rest_as_words", t_title_and_new_take_the_rest_as_words },
    { "drop_undo_standard_and_adopt", t_drop_undo_standard_and_adopt },
    { "the_lines_of_a_list_are_read", t_the_lines_of_a_list_are_read },
    { "a_line_of_another_form_gives_reason_1", t_a_line_of_another_form_gives_reason_1 },
    { "96_bytes_pass_and_97_not_and_640_under_other_limits", t_96_bytes_pass_and_97_not_and_640_under_other_limits },
    { "a_limit_of_0_refuses_everything", t_a_limit_of_0_refuses_everything },
    { "lines_are_given_one_by_one", t_lines_are_given_one_by_one })
