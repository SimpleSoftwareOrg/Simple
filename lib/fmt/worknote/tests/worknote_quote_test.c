#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/worknote/worknote.h"

#define ORDER "Rows come back in no fixed order"
#define SOURCE ORDER ".\nSort them  yourself,\r\n\tor use the key. " ORDER "."
#define ZHE4 "\xD0\xB6\xD0\xB6\xD0\xB6\xD0\xB6"
#define ZHE11 ZHE4 ZHE4 "\xD0\xB6\xD0\xB6\xD0\xB6"
#define ZHE12 ZHE4 ZHE4 ZHE4
#define LONG_END " the quote is here."

enum { LONG_SOURCE = 262144, REPEATED_ROOM = 64 };

static char long_source[LONG_SOURCE];

static bool answers(worknote_found found, worknote_truth truth, size_t place) {
    return found.truth == truth && found.place == place;
}

static bool says(const char *source, const char *quote, size_t place, worknote_found wanted) {
    return answers(worknote_quote_at(core_str_from_cstr(source), core_str_from_cstr(quote), place), wanted.truth, wanted.place);
}

static bool there(const char *source, const char *quote, size_t place) {
    return says(source, quote, place, (worknote_found){WORKNOTE_THERE, place});
}

static bool nowhere(const char *source, const char *quote, size_t place) {
    return says(source, quote, place, (worknote_found){WORKNOTE_NOT_THERE, 0});
}

static bool elsewhere(const char *source, const char *quote, size_t place, size_t right) {
    return says(source, quote, place, (worknote_found){WORKNOTE_ELSEWHERE, right});
}

static const char *repeated(const char *sign, uint32_t times) {
    static char text[REPEATED_ROOM];
    text[0] = '\0';
    for (uint32_t count = 0; count < times; count++) memcpy(text + count * strlen(sign), sign, strlen(sign) + 1u);
    return text;
}

static bool counts(const char *sign) {
    const char *few = repeated(sign, 11);
    const char *many;
    if (!nowhere(few, few, 0)) return false;
    many = repeated(sign, 12);
    return there(many, many, 0);
}

static bool never_counts(const char *sign) {
    const char *many = repeated(sign, 12);
    return nowhere(many, many, 0);
}

static void t_a_quote_at_its_place_is_there(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(SOURCE), 106);
    CHECK(test, there(SOURCE, ORDER, 0));
    CHECK(test, there(SOURCE, ORDER, 73));
    CHECK(test, there(SOURCE, SOURCE, 0));
}

static void t_a_quote_elsewhere_gets_the_right_place(ctest_t *test) {
    CHECK(test, elsewhere(SOURCE, ORDER, 5, 0));
    CHECK(test, elsewhere(SOURCE, ORDER, SIZE_MAX, 0));
    CHECK(test, elsewhere(SOURCE, "or use the key. Rows", 0, 57));
}

static void t_r6_a_quote_with_one_other_word_is_not_true(ctest_t *test) {
    CHECK(test, nowhere(SOURCE, "Rows come back in no mixed order", 0));
    CHECK(test, nowhere(SOURCE, "Rows come back in a fixed order", 0));
    CHECK(test, nowhere(SOURCE, "rows come back in no fixed order", 0));
}

static void t_r6_other_line_ends_are_true(ctest_t *test) {
    CHECK(test, there(SOURCE, "them yourself, or use the key", 39));
    CHECK(test, elsewhere(SOURCE, "them yourself, or use the key", 38, 39));
    CHECK(test, there(SOURCE, "\n Sort them yourself \n", 34));
    CHECK(test, there(SOURCE, "Sort \n\n them yourself", 34));
}

static void t_a_missing_blank_is_not_forgiven(ctest_t *test) {
    CHECK(test, nowhere(SOURCE, "Sort themyourself", 34));
}

static void t_half_a_word_is_not_a_quote(ctest_t *test) {
    CHECK(test, nowhere(SOURCE, "ows come back in no fixed order", 1));
    CHECK(test, nowhere(SOURCE, "Rows come back in no fix", 0));
    CHECK(test, elsewhere("concat and dog and cat and dog and", "cat and dog and", 0, 19));
}

static void t_edges_are_seen_only_in_ascii(ctest_t *test) {
    CHECK(test, nowhere("xxxxxxxxxxxxx", "xxxxxxxxxxxx", 0));
    CHECK(test, there(ZHE12 "\xD0\xB6", ZHE12, 0));
}

static void t_a_short_quote_proves_nothing(ctest_t *test) {
    static const char *const shorts[] = {"it works", "abc def ghi jk", "----------------", "____________________", ZHE11};
    for (size_t row = 0; row < sizeof shorts / sizeof shorts[0]; row++) CHECK(test, nowhere(shorts[row], shorts[row], 0));
    CHECK(test, there("abc def ghi jkl", "abc def ghi jkl", 0));
    CHECK(test, there("123 456 789 012", "123 456 789 012", 0));
    CHECK(test, there(ZHE12, ZHE12, 0));
}

static void t_signs_that_are_no_letters_do_not_count(ctest_t *test) {
    static const char *const named[] = {
        "\xE2\x80\x94", "\xE2\x80\xA2", "\xE2\x86\x92", "\xE2\x94\x80", "\xF0\x9F\x98\x80"};
    static const char *const ends[] = {
        "\xC2\x80", "\xC2\xBF", "\xC3\x97", "\xC3\xB7", "\xCC\x80", "\xCD\xAF",
        "\xE2\x80\x80", "\xE2\xAF\xBF", "\xE2\xB8\x80", "\xE3\x80\xBF", "\xEE\x80\x80", "\xEF\xA3\xBF",
        "\xEF\xB8\x80", "\xEF\xB9\xAF", "\xEF\xBC\x80", "\xEF\xBC\x8F", "\xEF\xBC\x9A", "\xEF\xBC\xA0",
        "\xEF\xBC\xBB", "\xEF\xBD\x80", "\xEF\xBD\x9B", "\xEF\xBD\xA5", "\xEF\xBF\xA0", "\xEF\xBF\xBF",
        "\xF0\x9F\x80\x80", "\xF0\x9F\xBF\xBF", "\xF3\xA0\x80\x80", "\xF4\x8F\xBF\xBF"};
    for (size_t row = 0; row < sizeof named / sizeof named[0]; row++) CHECK(test, never_counts(named[row]));
    for (size_t row = 0; row < sizeof ends / sizeof ends[0]; row++) CHECK(test, never_counts(ends[row]));
    CHECK(test, never_counts("\xD0"));
}

static void t_the_letters_beside_them_count(ctest_t *test) {
    static const char *const letters[] = {
        "\xC3\x80", "\xC3\x96", "\xC3\x98", "\xC3\xB6", "\xC3\xB8", "\xCB\x81",
        "\xCD\xB0", "\xE1\xBF\xBC", "\xE2\xB0\x80", "\xE3\x81\x81", "\xED\x9F\xBB", "\xEF\xA4\x80",
        "\xEF\xB7\xBB", "\xEF\xB9\xB0", "\xEF\xBC\x90", "\xEF\xBC\x99", "\xEF\xBC\xA1", "\xEF\xBC\xBA",
        "\xEF\xBD\x81", "\xEF\xBD\x9A", "\xEF\xBD\xA6", "\xEF\xBF\x9C", "\xF0\x9E\xBA\xBB", "\xF0\xA0\x80\x80"};
    for (size_t row = 0; row < sizeof letters / sizeof letters[0]; row++) CHECK(test, counts(letters[row]));
}

static void t_nothing_is_found_in_nothing(ctest_t *test) {
    CHECK(test, nowhere(SOURCE, "", 0));
    CHECK(test, nowhere("", ORDER, 0));
    CHECK(test, nowhere(SOURCE, SOURCE " x", 0));
}

static void t_the_end_of_a_long_source(ctest_t *test) {
    size_t head = sizeof long_source - strlen(LONG_END);
    worknote_found found;
    for (size_t place = 0; place < head; place++) long_source[place] = "ab "[place % 3u];
    memcpy(long_source + head, LONG_END, strlen(LONG_END));
    found = worknote_quote_at((core_str_t){long_source, sizeof long_source}, core_str_from_cstr("the quote is here."), 0);
    CHECK(test, answers(found, WORKNOTE_ELSEWHERE, 262126));
}

CTEST_SUITE("worknote_quote", {"a_quote_at_its_place_is_there", t_a_quote_at_its_place_is_there},
            {"a_quote_elsewhere_gets_the_right_place", t_a_quote_elsewhere_gets_the_right_place},
            {"r6_a_quote_with_one_other_word_is_not_true", t_r6_a_quote_with_one_other_word_is_not_true},
            {"r6_other_line_ends_are_true", t_r6_other_line_ends_are_true},
            {"a_missing_blank_is_not_forgiven", t_a_missing_blank_is_not_forgiven},
            {"half_a_word_is_not_a_quote", t_half_a_word_is_not_a_quote},
            {"edges_are_seen_only_in_ascii", t_edges_are_seen_only_in_ascii},
            {"a_short_quote_proves_nothing", t_a_short_quote_proves_nothing},
            {"signs_that_are_no_letters_do_not_count", t_signs_that_are_no_letters_do_not_count},
            {"the_letters_beside_them_count", t_the_letters_beside_them_count},
            {"nothing_is_found_in_nothing", t_nothing_is_found_in_nothing},
            {"the_end_of_a_long_source", t_the_end_of_a_long_source})
