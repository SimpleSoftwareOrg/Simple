#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/linematch/tests/linematch_kit.h"

enum { ROOM = 4096, MOST_LETTERS = LINEMATCH_STEPS - 3, FIRST_SIGN = 0x30, SIGNS = 17 };

typedef struct refusal_row {
    linematch_rc reason;
    const char *patterns[24];
} refusal_row;

static char pattern[ROOM];

static void expect_rows(ctest_t *test, const char *kind, const refusal_row *rows, size_t count) {
    for (size_t row = 0; row < count; row++) {
        for (const char *const *each = rows[row].patterns; *each != NULL; each++) {
            linematch_rc reason = linematch_kit_read(*each, kind);
            CHECK_EQ_STR(test, reason == rows[row].reason ? *each : "another answer", *each);
            CHECK(test, linematch_kit_empty() == (reason != LINEMATCH_GOOD));
        }
    }
}

static void t_extended_refusals(ctest_t *test) {
    static const refusal_row rows[] = {
        {LINEMATCH_BAD_GROUP, {"(a", "(((a", "(a\nb)"}},
        {LINEMATCH_BAD_SET,
         {"[a", "[]", "[^]", "[z-a]", "[a-z-9]", "[a-c-e]", "[[.a.]]", "[[=a=]]", "[[:foo:]]", "[[:alpha:]", "[:alpha:]", "[::]", "[a-[:digit:]]",
          "[a\nb]"}},
        {LINEMATCH_BAD_SET, {"[[:digit:]-z]", "[[:word:]]", "[[:alpha", "[", "[^", "[a-", "[[.", "[^:a:]"}},
        {LINEMATCH_NOTHING_TO_REPEAT, {"*a", "a|*b", "(*b)", "^*", "+a", "{2}a", "\\b*", "$*", "?a", "a\n*"}},
        {LINEMATCH_BAD_COUNT, {"a{2,1}", "a{}", "a{,,", "a{1,,", "a{1,2,3}", "{", "{x", "^{", "a|{x", "({x)", "{}"}},
        {LINEMATCH_OUTSIDE_ASCII, {"[\xD0\xB6]", "\x80", "a\xBF"}},
        {LINEMATCH_BACK_REFERENCE, {"\\1", "(a)\\2", "\\9"}},
        {LINEMATCH_LOOK_AROUND, {"(?:a)", "(?=a)", "(?i)a"}},
        {LINEMATCH_UNKNOWN_ESCAPE, {"a\\", "\\n", "\\t", "\\x41", "\\0", "\\'", "\\`", "\\\xD0\xB6", "\\\n", "\\\x7F", "\\Z"}},
    };
    expect_rows(test, "E", rows, sizeof rows / sizeof rows[0]);
}

static void t_basic_refusals(ctest_t *test) {
    static const refusal_row rows[] = {
        {LINEMATCH_BAD_GROUP, {"\\(a", "a\\)"}},
        {LINEMATCH_BAD_COUNT, {"a\\{1", "a\\{x\\}", "a\\{2,1\\}", "a\\{1}"}},
        {LINEMATCH_NOTHING_TO_REPEAT, {"\\{1\\}", "\\+a", "\\?a", "\\b*"}},
        {LINEMATCH_BACK_REFERENCE, {"\\1"}},
    };
    expect_rows(test, "G", rows, sizeof rows / sizeof rows[0]);
}

static void t_a_stray_bracket_needs_a_free_begin_and_end(ctest_t *test) {
    CHECK_EQ_U64(test, linematch_kit_read("a)|b", "E"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_read("a)|b", "Ei"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_read("a)|b", "Ew"), LINEMATCH_BAD_GROUP);
    CHECK_EQ_U64(test, linematch_kit_read("a)|b", "Ex"), LINEMATCH_BAD_GROUP);
    CHECK_EQ_U64(test, linematch_kit_read("(a)|b", "Ex"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_read("a)|b", "Gx"), LINEMATCH_GOOD);
}

static void t_strange_but_good(ctest_t *test) {
    static const refusal_row extended = {LINEMATCH_GOOD, {"[:]", "[\\]", "()", "a||b", "a**", "a+?", "a{2}{3}", "",
                                                      "a)", "a{", "a{x}", "a{1,x}", "a{1,2", "a{1x,,", "a{{", "(a){x"}};
    static const refusal_row basic = {LINEMATCH_GOOD, {"a\\|*b", "\\(\\*a\\)", "a\\}", "(a", "\\(?:a\\)", "*a", "\\(*a\\)", "^*"}};
    expect_rows(test, "E", &extended, 1);
    expect_rows(test, "G", &basic, 1);
}

static linematch_rc reads_letters(size_t count) {
    memset(pattern, 'a', count);
    return linematch_kit_compile((core_str_t){pattern, count}, core_str_from_cstr("E"));
}

static linematch_rc reads_groups(size_t count) {
    memset(pattern, '(', count);
    memset(pattern + count, ')', count);
    return linematch_kit_compile((core_str_t){pattern, 2u * count}, core_str_from_cstr("E"));
}

static linematch_rc reads_sets(size_t count) {
    for (size_t number = 0; number < count; number++) {
        char *each = pattern + 4u * number;
        memcpy(each, "[..]", 4);
        memset(each + 1, (int)(FIRST_SIGN + number / SIGNS), 1);
        memset(each + 2, (int)('a' + number % SIGNS), 1);
    }
    return linematch_kit_compile((core_str_t){pattern, 4u * count}, core_str_from_cstr("E"));
}

static void t_the_limits(ctest_t *test) {
    static const refusal_row good = {LINEMATCH_GOOD, {"x{255}{8}", ".{255}{4}", "a{255}", "a{255,}", "(x{255}{8})*"}};
    static const refusal_row large = {LINEMATCH_TOO_LARGE, {"x{255}{9}", "(ab){255}{4}", "a{256}", "a{99999999999}", "a{1,256}", "a{256,}", "a{4294967297}",
                                          "(x{255}{8})*b?"}};
    CHECK_EQ_U64(test, reads_letters(MOST_LETTERS), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_program()->step_count, LINEMATCH_STEPS);
    CHECK(test, linematch_kit_find((core_str_t){pattern, MOST_LETTERS}, 0));
    CHECK_EQ_U64(test, reads_letters(MOST_LETTERS + 1), LINEMATCH_TOO_LARGE);
    expect_rows(test, "E", &good, 1);
    expect_rows(test, "E", &large, 1);
    CHECK_EQ_U64(test, linematch_kit_read("x{255}{8}", "E"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_program()->step_count, 2043);
    CHECK_EQ_U64(test, linematch_kit_read(".{255}{4}", "E"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_program()->step_count, 2043);
    CHECK_EQ_U64(test, reads_groups(LINEMATCH_DEPTH - 1), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, reads_groups(LINEMATCH_DEPTH), LINEMATCH_TOO_LARGE);
    CHECK_EQ_U64(test, reads_sets(LINEMATCH_SETS), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_program()->set_count, LINEMATCH_SETS);
    CHECK_EQ_U64(test, reads_sets(LINEMATCH_SETS + 1), LINEMATCH_TOO_LARGE);
}

static void t_an_equal_set_is_used_again(ctest_t *test) {
    CHECK_EQ_U64(test, linematch_kit_read("[ab][ba]\\s[[:space:]]", "E"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_program()->set_count, 2);
}

static void t_a_refused_program_matches_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, linematch_kit_read("a", "E"), LINEMATCH_GOOD);
    CHECK(test, linematch_kit_find(core_str_from_cstr("a"), 0));
    CHECK_EQ_U64(test, linematch_kit_read("(a", "E"), LINEMATCH_BAD_GROUP);
    CHECK(test, linematch_kit_empty());
    CHECK(test, !linematch_kit_find(core_str_from_cstr("a"), 0));
}

static void t_case_is_folded_for_latin_only(ctest_t *test) {
    CHECK_EQ_U64(test, linematch_kit_read("\xD0\xB6", "Ei"), LINEMATCH_OUTSIDE_ASCII);
    CHECK_EQ_U64(test, linematch_kit_read("\xD0\xB6", "Fi"), LINEMATCH_OUTSIDE_ASCII);
    CHECK_EQ_U64(test, linematch_kit_read("aB9", "Ei"), LINEMATCH_GOOD);
    CHECK(test, linematch_kit_find(core_str_from_cstr("xAb9"), 0));
    CHECK_EQ_U64(test, linematch_kit_memory()->found[0], 1);
    CHECK_EQ_U64(test, linematch_kit_memory()->found[1], 4);
    CHECK_EQ_U64(test, linematch_kit_read("[^b]", "Ei"), LINEMATCH_GOOD);
    CHECK(test, !linematch_kit_find(core_str_from_cstr("Bb"), 0));
}

static void t_a_range_that_cuts_the_small_letters_is_unclear(ctest_t *test) {
    static const refusal_row cut = {LINEMATCH_BAD_SET, {"[A-z]", "[Z-{]", "[a-~]", "[_-z]", "[B-~]", "[`-a]", "[z-{]"}};
    static const refusal_row whole = {LINEMATCH_GOOD, {"[a-z]", "[A-Z]", "[!-_]", "[ -~]", "[A-{]", "[{-~]", "[Z-`]", "[a-a]"}};
    expect_rows(test, "Ei", &cut, 1);
    expect_rows(test, "Ei", &whole, 1);
    CHECK_EQ_U64(test, linematch_kit_read("[A-z]", "E"), LINEMATCH_GOOD);
}

CTEST_SUITE("linematch_refusal", {"extended_refusals", t_extended_refusals}, {"basic_refusals", t_basic_refusals},
            {"a_stray_bracket_needs_a_free_begin_and_end", t_a_stray_bracket_needs_a_free_begin_and_end},
            {"strange_but_good", t_strange_but_good}, {"the_limits", t_the_limits}, {"an_equal_set_is_used_again", t_an_equal_set_is_used_again},
            {"a_refused_program_matches_nothing", t_a_refused_program_matches_nothing},
            {"a_range_that_cuts_the_small_letters_is_unclear", t_a_range_that_cuts_the_small_letters_is_unclear},
            {"case_is_folded_for_latin_only", t_case_is_folded_for_latin_only})
