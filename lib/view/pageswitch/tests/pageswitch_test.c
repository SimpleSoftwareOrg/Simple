#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageswitch/pageswitch.h"

enum { PAGESWITCH_TEST_NAMES = 4, PAGESWITCH_TEST_LONG = 4096 };

static const char *const pageswitch_test_table[PAGESWITCH_TEST_NAMES] = {"/bar", "/bar/extra", "knowhow", "posting"};

static char pageswitch_test_long[PAGESWITCH_TEST_LONG + 1];

static bool pageswitch_test_read(const char *text, pageswitch_result *result) {
    core_str_t line = text == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(text);
    return pageswitch_read(line, pageswitch_test_table, PAGESWITCH_TEST_NAMES, result);
}

static void pageswitch_expect_empty(ctest_t *test, const char *text) {
    pageswitch_result result;
    CHECK(test, pageswitch_test_read(text, &result));
    CHECK(test, result.understood);
    CHECK_EQ_U64(test, result.bits, 0);
    CHECK_EQ_U64(test, result.bad_len, 0);
}

static void t_empty_and_blanks_only_give_no_bits(ctest_t *test) {
    pageswitch_expect_empty(test, NULL);
    pageswitch_expect_empty(test, "");
    pageswitch_expect_empty(test, "   \t  ");
}

static void t_one_all_twice_and_blanks_around_names(ctest_t *test) {
    pageswitch_result result;
    CHECK(test, pageswitch_test_read("/bar", &result));
    CHECK(test, result.understood && result.bits == 1u);
    CHECK(test, pageswitch_test_read("/bar,/bar/extra,knowhow,posting", &result));
    CHECK(test, result.understood && result.bits == 15u);
    CHECK(test, pageswitch_test_read("  knowhow , \t /bar , knowhow ", &result));
    CHECK(test, result.understood && result.bits == 5u);
}

static void t_commas_at_edges_or_doubled_are_not_understood(ctest_t *test) {
    static const char *const bad_lines[] = {",", " , ", ",/bar", "/bar,", "/bar, ", "/bar,,posting"};
    pageswitch_result result;
    for (size_t index = 0; index < sizeof bad_lines / sizeof bad_lines[0]; index++) {
        CHECK(test, !pageswitch_test_read(bad_lines[index], &result));
        CHECK(test, !result.understood && result.bits == 0);
        CHECK_EQ_STR(test, result.bad, "(empty)");
    }
}

static void t_prefix_suffix_and_upper_case_are_not_understood(ctest_t *test) {
    static const char *const bad_lines[] = {"/bar,/ba", "/bar,/bar/ext", "/bar,knowhow2", "/bar,KNOWHOW", "/BAR", "/bar/"};
    static const char *const bad_names[] = {"/ba", "/bar/ext", "knowhow2", "KNOWHOW", "/BAR", "/bar/"};
    pageswitch_result result;
    for (size_t index = 0; index < sizeof bad_lines / sizeof bad_lines[0]; index++) {
        CHECK(test, !pageswitch_test_read(bad_lines[index], &result));
        CHECK(test, !result.understood && result.bits == 0);
        CHECK_EQ_STR(test, result.bad, bad_names[index]);
    }
}

static void t_non_ascii_and_control_bytes_report_not_readable(ctest_t *test) {
    static const char *const bad_lines[] = {"/bar,\xc3\xa9", "/bar,\x7f", "/bar,a\nb", "/bar,bad\x01"};
    pageswitch_result result;
    for (size_t index = 0; index < sizeof bad_lines / sizeof bad_lines[0]; index++) {
        CHECK(test, !pageswitch_test_read(bad_lines[index], &result));
        CHECK(test, !result.understood && result.bits == 0);
        CHECK_EQ_STR(test, result.bad, "(not readable)");
    }
}

static void t_bad_entry_is_cut_at_thirty_two_bytes_and_long_input_works(ctest_t *test) {
    pageswitch_result result;
    memset(pageswitch_test_long, 'x', PAGESWITCH_TEST_LONG);
    pageswitch_test_long[PAGESWITCH_TEST_LONG] = '\0';
    CHECK(test, !pageswitch_test_read(pageswitch_test_long, &result));
    CHECK(test, !result.understood && result.bits == 0 && result.bad_len == 32);
    CHECK_EQ_STR(test, result.bad, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
    pageswitch_test_long[32] = '\0';
    CHECK(test, !pageswitch_test_read(pageswitch_test_long, &result));
    CHECK_EQ_U64(test, result.bad_len, 32);
    pageswitch_test_long[32] = '\x01';
    pageswitch_test_long[33] = '\0';
    CHECK(test, !pageswitch_test_read(pageswitch_test_long, &result));
    CHECK_EQ_STR(test, result.bad, "(not readable)");
}

static void t_first_bad_entry_is_reported_and_count_limit_holds(ctest_t *test) {
    pageswitch_result result;
    CHECK(test, !pageswitch_test_read("/bar,first_bad,second_bad", &result));
    CHECK(test, !result.understood && result.bits == 0);
    CHECK_EQ_STR(test, result.bad, "first_bad");
    CHECK(test, !pageswitch_read(core_str_from_cstr("a"), NULL, 65, &result));
    CHECK(test, !result.understood && result.bits == 0);
    CHECK_EQ_STR(test, result.bad, "(not readable)");
}

static void t_many_commas_in_four_kilobytes_fail_cleanly(ctest_t *test) {
    pageswitch_result result;
    memset(pageswitch_test_long, ',', PAGESWITCH_TEST_LONG);
    pageswitch_test_long[PAGESWITCH_TEST_LONG] = '\0';
    CHECK(test, !pageswitch_test_read(pageswitch_test_long, &result));
    CHECK(test, !result.understood && result.bits == 0);
    CHECK_EQ_STR(test, result.bad, "(empty)");
}

static void t_many_valid_names_in_four_kilobytes_succeed(ctest_t *test) {
    pageswitch_result result;
    size_t used = 0;
    while (used + 5u <= PAGESWITCH_TEST_LONG) {
        if (used > 0) pageswitch_test_long[used++] = ',';
        memcpy(pageswitch_test_long + used, "/bar", 4);
        used += 4;
    }
    pageswitch_test_long[used] = '\0';
    CHECK(test, pageswitch_test_read(pageswitch_test_long, &result));
    CHECK(test, result.understood && result.bits == 1u);
}

typedef struct pageswitch_test_known {
    const char *line;
    uint64_t bits;
    const char *bad;
} pageswitch_test_known;

static const pageswitch_test_known pageswitch_test_lines[] = {
    {"/bar,/psots", 1u, "/psots"},        {"/psots,/bar", 1u, "/psots"},          {"/psots,/bar,/later,posting", 9u, "/psots"},
    {"/bar,,posting", 9u, "(empty)"},     {",/bar", 1u, "(empty)"},               {"/bar,", 1u, "(empty)"},
    {"/bar,\x01", 1u, "(not readable)"},   {"/bar,/night/{night}/money", 1u, "/night/{night}/money"},
    {"/psots", 0u, "/psots"},             {",", 0u, "(empty)"},                   {"/BAR, /ba", 0u, "/BAR"},
    {"/bar;posting", 0u, "/bar;posting"}, {"/bar,/bar", 1u, ""},                  {"", 0u, ""},
    {" \t ", 0u, ""},                     {"posting , /bar/extra", 10u, ""},
};

static void t_the_known_names_stay_when_one_is_unknown(ctest_t *test) {
    pageswitch_result result;
    for (size_t index = 0; index < sizeof pageswitch_test_lines / sizeof pageswitch_test_lines[0]; index++) {
        const pageswitch_test_known *one = &pageswitch_test_lines[index];
        bool understood = one->bad[0] == '\0';
        CHECK(test, pageswitch_read_known(core_str_from_cstr(one->line), pageswitch_test_table, PAGESWITCH_TEST_NAMES, &result) == understood);
        CHECK(test, result.understood == understood);
        CHECK_EQ_U64(test, result.bits, one->bits);
        CHECK_EQ_STR(test, result.bad, one->bad);
        CHECK(test, pageswitch_test_read(one->line, &result) == understood);
        CHECK_EQ_U64(test, result.bits, understood ? one->bits : 0u);
    }
}

static void t_known_names_need_a_sound_call(ctest_t *test) {
    pageswitch_result result;
    CHECK(test, !pageswitch_read_known(core_str_from_cstr("/bar"), pageswitch_test_table, PAGESWITCH_MAX_NAMES + 1, &result));
    CHECK_EQ_U64(test, result.bits, 0);
    CHECK(test, !pageswitch_read_known(core_str_from_cstr("/bar"), NULL, 1, &result) && result.bits == 0);
    CHECK(test, !pageswitch_read_known((core_str_t){NULL, 4}, pageswitch_test_table, PAGESWITCH_TEST_NAMES, &result) && result.bits == 0);
    CHECK(test, !pageswitch_read_known(core_str_from_cstr("/bar"), pageswitch_test_table, PAGESWITCH_TEST_NAMES, NULL));
}

CTEST_SUITE("pageswitch",
            {"the_known_names_stay_when_one_is_unknown", t_the_known_names_stay_when_one_is_unknown},
            {"known_names_need_a_sound_call", t_known_names_need_a_sound_call},
            {"empty_and_blanks_only_give_no_bits", t_empty_and_blanks_only_give_no_bits},
            {"one_all_twice_and_blanks_around_names", t_one_all_twice_and_blanks_around_names},
            {"commas_at_edges_or_doubled_are_not_understood", t_commas_at_edges_or_doubled_are_not_understood},
            {"prefix_suffix_and_upper_case_are_not_understood", t_prefix_suffix_and_upper_case_are_not_understood},
            {"non_ascii_and_control_bytes_report_not_readable", t_non_ascii_and_control_bytes_report_not_readable},
            {"bad_entry_is_cut_at_thirty_two_bytes_and_long_input_works", t_bad_entry_is_cut_at_thirty_two_bytes_and_long_input_works},
            {"first_bad_entry_is_reported_and_count_limit_holds", t_first_bad_entry_is_reported_and_count_limit_holds},
            {"many_commas_in_four_kilobytes_fail_cleanly", t_many_commas_in_four_kilobytes_fail_cleanly},
            {"many_valid_names_in_four_kilobytes_succeed", t_many_valid_names_in_four_kilobytes_succeed})
