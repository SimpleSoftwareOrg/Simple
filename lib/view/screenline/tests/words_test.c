#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenline/screenline.h"

static const screenline_limits club_lines = {96, 16, 1552, 0};

static bool sline_refused_by_name(const char *text, const char *word, uint16_t reason) {
    screenline line;
    if (screenline_read(&club_lines, core_str_from_cstr(text), &line) != reason) return false;
    return core_str_eq(line.words, core_str_from_cstr(word));
}

static void t_an_unknown_word_is_refused_by_its_name(ctest_t *test) {
    CHECK(test, sline_refused_by_name("hide coming", "hide", 2));
    CHECK(test, sline_refused_by_name("Close coming", "Close", 2));
    CHECK(test, sline_refused_by_name("closed", "closed", 2));
}

static void t_layout_is_refused_by_its_name(ctest_t *test) {
    CHECK(test, sline_refused_by_name("layout h(a,b)", "layout", 2));
}

static void t_left_right_into_and_share_come_later(ctest_t *test) {
    screenline line;
    static const char *const later[] = {"left a b", "right a", "into a", "share"};
    for (size_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, screenline_read(&club_lines, core_str_from_cstr(later[index]), &line), 3);
    }
}

static void t_the_numbers_of_the_words_and_reasons_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, SCREENLINE_MOVE, 1);
    CHECK_EQ_U64(test, SCREENLINE_TITLE, 6);
    CHECK_EQ_U64(test, SCREENLINE_ADOPT, 11);
    CHECK_EQ_U64(test, SCREENLINE_ONLY, 17);
    CHECK_EQ_U64(test, SCREENREASON_FORM, 1);
    CHECK_EQ_U64(test, SCREENREASON_TITLE, 18);
    CHECK_EQ_U64(test, SCREENREASON_GROUP, 24);
    CHECK_EQ_U64(test, SCREENREASON_FILTER, 34);
    CHECK_EQ_U64(test, SCREENREASON_WEIGHT, 38);
    CHECK_EQ_U64(test, SCREENREASON_COMPILED, 43);
}

static void t_a_name_is_a_letter_and_up_to_23_more_without_two_underscores(ctest_t *test) {
    CHECK(test, screenline_is_name(core_str_from_cstr("a")));
    CHECK(test, screenline_is_name(core_str_from_cstr("abcdefghijklmnopqrstuvwx")));
    CHECK(test, screenline_is_name(core_str_from_cstr("my_1")));
    CHECK(test, !screenline_is_name(core_str_from_cstr("abcdefghijklmnopqrstuvwxy")));
    CHECK(test, !screenline_is_name(core_str_from_cstr("a__b")));
    CHECK(test, !screenline_is_name(core_str_from_cstr("1a")));
    CHECK(test, !screenline_is_name(core_str_from_cstr("A")));
    CHECK(test, !screenline_is_name(core_str_from_cstr("a.b")));
    CHECK(test, !screenline_is_name(core_str_from_cstr("")));
}

static uint16_t sline_title_of(const char *letter, size_t count) {
    static char words[256];
    size_t size = strlen(letter);
    for (size_t index = 0; index < count; index++) memcpy(words + index * size, letter, size);
    return screenline_title((core_str_t){words, count * size});
}

static void t_a_title_has_1_to_40_letters_in_two_scripts(ctest_t *test) {
    CHECK_EQ_U64(test, sline_title_of("a", 0), 18);
    CHECK_EQ_U64(test, sline_title_of("a", 1), 0);
    CHECK_EQ_U64(test, sline_title_of("a", 40), 0);
    CHECK_EQ_U64(test, sline_title_of("a", 41), 18);
    CHECK_EQ_U64(test, sline_title_of("\xd0\xb1", 40), 0);
    CHECK_EQ_U64(test, sline_title_of("\xd0\xb1", 41), 18);
}

static void t_a_title_has_at_most_88_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sline_title_of("\xe2\x98\x95", 29), 0);
    CHECK_EQ_U64(test, sline_title_of("\xe2\x98\x95", 30), 18);
    CHECK_EQ_U64(test, sline_title_of("\xf0\x9f\x8d\xba", 22), 0);
    CHECK_EQ_U64(test, sline_title_of("\xf0\x9f\x8d\xba", 23), 18);
}

static void t_a_title_shows_every_sign(ctest_t *test) {
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("a\xe2\x80\x8b" "b")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("a\xe2\x80\xae" "b")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("a\x7f")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("a\x01")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("a\xc3")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr(" a")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("a ")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("a  b")), 18);
    CHECK_EQ_U64(test, screenline_title(core_str_from_cstr("\xe2\x98\x95\xef\xb8\x8f")), 0);
}

static void t_a_title_line_with_a_hidden_sign_gives_reason_18(ctest_t *test) {
    screenline line;
    CHECK_EQ_U64(test, screenline_read(&club_lines, core_str_from_cstr("title a\xe2\x80\x8b"), &line), 18);
    CHECK_EQ_U64(test, screenline_read(&club_lines, core_str_from_cstr("new my_a a\xe2\x80\x8b"), &line), 18);
}

static uint8_t copy_is(const char *name, const char *wanted) {
    core_str_t block = {NULL, 0};
    uint8_t copy = screenline_copy_of(core_str_from_cstr(name), &block);
    return core_str_eq(block, core_str_from_cstr(wanted)) ? copy : 99;
}

static void t_a_copy_sign_is_an_underscore_and_2_to_9(ctest_t *test) {
    CHECK_EQ_U64(test, copy_is("restock_2", "restock"), 2);
    CHECK_EQ_U64(test, copy_is("restock_9", "restock"), 9);
    CHECK_EQ_U64(test, copy_is("restock", "restock"), 1);
    CHECK_EQ_U64(test, copy_is("restock_1", "restock_1"), 1);
    CHECK_EQ_U64(test, copy_is("restock_10", "restock_10"), 1);
    CHECK_EQ_U64(test, copy_is("a_2", "a"), 2);
    CHECK_EQ_U64(test, copy_is("no name", ""), 0);
}

CTEST_SUITE("screenline_words",
    { "an_unknown_word_is_refused_by_its_name", t_an_unknown_word_is_refused_by_its_name },
    { "layout_is_refused_by_its_name", t_layout_is_refused_by_its_name },
    { "left_right_into_and_share_come_later", t_left_right_into_and_share_come_later },
    { "the_numbers_of_the_words_and_reasons_are_fixed", t_the_numbers_of_the_words_and_reasons_are_fixed },
    { "a_name_is_a_letter_and_up_to_23_more", t_a_name_is_a_letter_and_up_to_23_more_without_two_underscores },
    { "a_title_has_1_to_40_letters_in_two_scripts", t_a_title_has_1_to_40_letters_in_two_scripts },
    { "a_title_has_at_most_88_bytes", t_a_title_has_at_most_88_bytes },
    { "a_title_shows_every_sign", t_a_title_shows_every_sign },
    { "a_title_line_with_a_hidden_sign_gives_reason_18", t_a_title_line_with_a_hidden_sign_gives_reason_18 },
    { "a_copy_sign_is_an_underscore_and_2_to_9", t_a_copy_sign_is_an_underscore_and_2_to_9 })
