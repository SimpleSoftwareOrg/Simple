#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "lib/ds/guardfiles/tests/guardfiles_kit.h"

#define RUN(test, cases) run((test), (cases), sizeof(cases) / sizeof(cases)[0])

static void run(ctest_t *test, const guardfiles_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_U64(test, guardfiles_kit_run(&cases[index]), cases[index].answer);
}

static void t_a_new_line_is_looser_when_lines_let_through(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_open", "one\n", "one\ntwo\n", GUARDFILES_LOOSER},     {"lines_open", "one\ntwo\n", "two\n", GUARDFILES_STRICTER},
        {"lines_open", "one\n", "two\n", GUARDFILES_LOOSER},          {"lines_open", "one\n", "one\none\n", GUARDFILES_LOOSER},
        {"lines_open", "one\ntwo\n", "", GUARDFILES_STRICTER},        {"lines_open", "", "", GUARDFILES_EQUAL},
        {"lines_open", "one\n", " one\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_a_line_less_is_looser_when_lines_ask(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_shut", "one\n", "one\ntwo\n", GUARDFILES_STRICTER}, {"lines_shut", "one\ntwo\n", "two\n", GUARDFILES_LOOSER},
        {"lines_shut", "one\n", "two\n", GUARDFILES_LOOSER},        {"lines_shut", "one\none\n", "one\n", GUARDFILES_LOOSER},
        {"lines_shut", "one 5\n", "one 4\n", GUARDFILES_LOOSER},    {"lines_shut", "one 4\n", "one 5\n", GUARDFILES_LOOSER},
        {"lines_shut", "one\n", "#one\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_a_moved_line_is_equal(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_open", "one\ntwo\nthree 3\n", "three 3\none\ntwo\n", GUARDFILES_EQUAL},
        {"lines_shut", "one\ntwo\nthree\nfour\n", "four\nthree\ntwo\none\n", GUARDFILES_EQUAL},
        {"numbers_max", "one = 1\ntwo = 2\n", "two = 2\none = 1\n", GUARDFILES_EQUAL},
    };
    RUN(test, cases);
}

static void t_empty_lines_and_comments_do_not_matter(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_open", "one\n", "# two\n\n \t\none\n# three\n", GUARDFILES_EQUAL},
        {"lines_shut", "# two\n\none\n", "one\n", GUARDFILES_EQUAL},
        {"numbers_min", "# two\n\none = 1\n", "\none = 1\n", GUARDFILES_EQUAL},
        {"lines_open", "one\n", "one\n # two\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_a_higher_number_on_an_exception_is_looser(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_open", "one 5\n", "one 6\n", GUARDFILES_LOOSER},   {"lines_open", "one 5\n", "one 4\n", GUARDFILES_STRICTER},
        {"lines_open", "one 9\n", "one 10\n", GUARDFILES_LOOSER},  {"lines_open", "one\t10\n", "one\t9\n", GUARDFILES_STRICTER},
        {"lines_open", "one=5\n", "one=4\n", GUARDFILES_STRICTER}, {"lines_open", "5\n", "4\n", GUARDFILES_STRICTER},
        {"lines_open", "one 05\n", "one 5\n", GUARDFILES_EQUAL},
    };
    RUN(test, cases);
}

static void t_only_a_whole_number_at_the_end_is_one(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_open", "one5\n", "one4\n", GUARDFILES_LOOSER},     {"lines_open", "one 1.5\n", "one 1.4\n", GUARDFILES_LOOSER},
        {"lines_open", "one:5\n", "one:4\n", GUARDFILES_LOOSER},   {"lines_open", "one -4\n", "one -5\n", GUARDFILES_LOOSER},
        {"lines_open", "one 5 a\n", "one 4 a\n", GUARDFILES_LOOSER}, {"lines_open", "one 5\n", "one \n", GUARDFILES_LOOSER},
        {"lines_open", "one \n", "one 0\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_named_columns_are_numbers(ctest_t *test) {
    static const char way[] = "lines_open\tnumbers=1,2";
    static const guardfiles_kit_case cases[] = {
        {way, "1\t9\tone\n", "1\t10\tone\n", GUARDFILES_LOOSER},  {way, "1\t9\tone\n", "2\t9\tone\n", GUARDFILES_LOOSER},
        {way, "2\t9\tone\n", "1\t9\tone\n", GUARDFILES_STRICTER}, {way, "2\t9\tone\n", "1\t10\tone\n", GUARDFILES_LOOSER},
        {way, "2\t9\tone\n", "3\t8\tone\n", GUARDFILES_LOOSER},   {way, "2\t9\tone\n", "2\t8\ttwo\n", GUARDFILES_LOOSER},
        {way, "2\t9\tone 5\n", "2\t9\tone 4\n", GUARDFILES_LOOSER}, {way, "1\t9\tone\n", "1\t9\tone\t\n", GUARDFILES_LOOSER},
        {way, "1\t9\n", "1\t8\n", GUARDFILES_STRICTER},
    };
    RUN(test, cases);
}

static void t_lines_with_the_same_words_are_paired_by_their_numbers(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_open", "one 3\none 5\n", "one 5\none 3\n", GUARDFILES_EQUAL},
        {"lines_open", "one 3\none 5\n", "one 5\n", GUARDFILES_STRICTER},
        {"lines_open", "one 3\none 5\n", "one 4\n", GUARDFILES_STRICTER},
        {"lines_open", "one 3\none 5\n", "one 5\none 4\n", GUARDFILES_LOOSER},
        {"lines_open", "one 3\n", "one 3\none 1\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_words_for_people_count_for_nothing(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"lines_open words=2", "one\twhy 5\n", "one\tother 6\n", GUARDFILES_EQUAL},
        {"lines_open words=2", "one\twhy\n", "one\n", GUARDFILES_EQUAL},
        {"lines_open words=2", "one\twhy\n", "two\twhy\n", GUARDFILES_LOOSER},
        {"lines_open words=2", "one\twhy\t5\n", "one\tother\t4\n", GUARDFILES_STRICTER},
        {"lines_open words=2", "one\twhy\ta\n", "one\twhy\tb\n", GUARDFILES_LOOSER},
        {"lines_open words=3 numbers=2", "one\t5\twhy\n", "one\t4\tother\n", GUARDFILES_STRICTER},
        {"lines_shut words=2", "one\twhy\ntwo\n", "two\tnew\none\tother\n", GUARDFILES_EQUAL},
        {"lines_shut words=2", "one\twhy\n", "two\twhy\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_a_limit_goes_up_or_down(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"numbers_max", "one = 5\n", "one = 6\n", GUARDFILES_LOOSER},  {"numbers_max", "one = 5\n", "one = 4\n", GUARDFILES_STRICTER},
        {"numbers_min", "one = 5\n", "one = 6\n", GUARDFILES_STRICTER}, {"numbers_min", "one = 5\n", "one = 4\n", GUARDFILES_LOOSER},
        {"numbers_max", "one = 5\n", "one=5\n", GUARDFILES_EQUAL},     {"numbers_max", "one = 9\ntwo = 1\n", "one = 8\ntwo = 2\n", GUARDFILES_LOOSER},
    };
    RUN(test, cases);
}

static void t_a_limit_that_is_gone_or_new_is_not_known(ctest_t *test) {
    static const guardfiles_kit_case cases[] = {
        {"numbers_max", "one = 5\ntwo = 1\n", "one = 5\n", GUARDFILES_NOT_KNOWN},
        {"numbers_max", "one = 5\n", "one = 5\ntwo = 1\n", GUARDFILES_NOT_KNOWN},
        {"numbers_min", "one = 5\n", "One = 5\n", GUARDFILES_NOT_KNOWN},
    };
    RUN(test, cases);
}

CTEST_SUITE("guardfiles_lines",
            {"a_new_line_is_looser_when_lines_let_through", t_a_new_line_is_looser_when_lines_let_through},
            {"a_line_less_is_looser_when_lines_ask", t_a_line_less_is_looser_when_lines_ask},
            {"a_moved_line_is_equal", t_a_moved_line_is_equal},
            {"empty_lines_and_comments_do_not_matter", t_empty_lines_and_comments_do_not_matter},
            {"a_higher_number_on_an_exception_is_looser", t_a_higher_number_on_an_exception_is_looser},
            {"only_a_whole_number_at_the_end_is_one", t_only_a_whole_number_at_the_end_is_one},
            {"named_columns_are_numbers", t_named_columns_are_numbers},
            {"lines_with_the_same_words_are_paired_by_their_numbers", t_lines_with_the_same_words_are_paired_by_their_numbers},
            {"words_for_people_count_for_nothing", t_words_for_people_count_for_nothing},
            {"a_limit_goes_up_or_down", t_a_limit_goes_up_or_down},
            {"a_limit_that_is_gone_or_new_is_not_known", t_a_limit_that_is_gone_or_new_is_not_known})
