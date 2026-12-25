#include "ctest/ctest.h"
#include "lib/view/screentext/screentext.h"

enum { TEXT_TEST_BYTES = 64 };

static unsigned char text_test_place[TEXT_TEST_BYTES];

static core_str_t text_test_folded(const char *text) {
    return screentext_folded(text_test_place, sizeof text_test_place, core_str_from_cstr(text));
}

static void t_an_address_is_found_in_other_alphabets_too(ctest_t *test) {
    static const char *const wrong[] = {"evil.com", "www.x", "http://x", "name@evil.de", "\xD0\xBA\xD0\xBB\xD1\x83\xD0\xB1.\xD0\xB1\xD0\xB3"};
    static const char *const good[] = {"See you", "20.5 l", "No. 7", "3.com3"};
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) CHECK(test, screentext_has_address(text_test_folded(wrong[index])));
    for (size_t index = 0; index < sizeof good / sizeof *good; index++) CHECK(test, !screentext_has_address(text_test_folded(good[index])));
}

static void t_a_date_is_no_telephone_number(ctest_t *test) {
    CHECK(test, screentext_has_telephone(text_test_folded("0888 123 456")));
    CHECK(test, !screentext_has_telephone(text_test_folded("2026-12-31")));
    CHECK(test, !screentext_has_telephone(text_test_folded("31/12/2026")));
}

static void t_marks_nobody_sees_are_found(ctest_t *test) {
    CHECK(test, screentext_has_hidden(core_str_from_cstr("a\xE2\x80\x8B")));
    CHECK(test, screentext_has_hidden(core_str_from_cstr("\xE2\xA0\x80")));
    CHECK(test, !screentext_has_hidden(core_str_from_cstr("Quiz night")));
}

static void t_only_spaces_are_blank_and_letters_are_counted(ctest_t *test) {
    CHECK(test, screentext_blank(core_str_from_cstr(" \n\xC2\xA0")));
    CHECK(test, !screentext_blank(core_str_from_cstr(" a ")));
    CHECK_EQ_U64(test, screentext_letters(core_str_from_cstr("a\xD0\xB1\xE2\x82\xAC")), 3);
}

static void t_twelve_lines_and_two_empty_ones_are_the_most(ctest_t *test) {
    CHECK(test, !screentext_has_gap(core_str_from_cstr("a\n\n\nb")));
    CHECK(test, screentext_has_gap(core_str_from_cstr("a\n\n\n\nb")));
    CHECK(test, !screentext_has_gap(core_str_from_cstr("1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12")));
    CHECK(test, screentext_has_gap(core_str_from_cstr("1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13")));
}

static void t_folding_ends_with_the_room(ctest_t *test) {
    CHECK_EQ_U64(test, screentext_folded(text_test_place, 3, core_str_from_cstr("abcd")).len, 3);
    CHECK_EQ_U64(test, screentext_folded(text_test_place, 0, core_str_from_cstr("abcd")).len, 0);
}

CTEST_SUITE("screentext", {"an_address_is_found_in_other_alphabets_too", t_an_address_is_found_in_other_alphabets_too},
            {"a_date_is_no_telephone_number", t_a_date_is_no_telephone_number},
            {"marks_nobody_sees_are_found", t_marks_nobody_sees_are_found},
            {"only_spaces_are_blank_and_letters_are_counted", t_only_spaces_are_blank_and_letters_are_counted},
            {"twelve_lines_and_two_empty_ones_are_the_most", t_twelve_lines_and_two_empty_ones_are_the_most},
            {"folding_ends_with_the_room", t_folding_ends_with_the_room})
