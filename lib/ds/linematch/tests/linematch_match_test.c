#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/linematch/tests/linematch_kit.h"

enum { PAIRS = 4 };

typedef struct match_row {
    const char *kind;
    const char *pattern;
    const char *line;
    size_t from;
    uint32_t marks[2 * PAIRS];
} match_row;

static void expect_match(ctest_t *test, const match_row *row) {
    const linematch_memory *memory = linematch_kit_memory();
    CHECK_EQ_U64(test, linematch_kit_read(row->pattern, row->kind), LINEMATCH_GOOD);
    CHECK_EQ_STR(test, linematch_kit_find(core_str_from_cstr(row->line), row->from) ? row->pattern : "nothing", row->pattern);
    for (size_t place = 0; place < 2u * (linematch_kit_program()->groups + 1u) && place < 2u * PAIRS; place++) {
        CHECK_EQ_U64(test, memory->found[place], row->marks[place]);
    }
}

static void expect_nothing(ctest_t *test, const char *pattern, const char *line, size_t from) {
    CHECK_EQ_U64(test, linematch_kit_read(pattern, "E"), LINEMATCH_GOOD);
    CHECK_EQ_STR(test, linematch_kit_find(core_str_from_cstr(line), from) ? pattern : "nothing", "nothing");
    CHECK_EQ_U64(test, linematch_kit_memory()->found[0], linematch_none);
}

static void t_the_longest_of_the_leftmost_wins(ctest_t *test) {
    static const match_row rows[] = {
        {"E", "a|ab", "xab", 0, {1, 3}},          {"E", "abcd|c", "abcd", 0, {0, 4}},       {"E", "b|abc", "abcd", 0, {0, 3}},
        {"E", "a|bcd", "abcd", 0, {0, 1}},        {"E", "ab|abcd|abc", "abcde", 0, {0, 4}},
    };
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        expect_match(test, &rows[place]);
    }
}

static void t_an_empty_match_comes_first(ctest_t *test) {
    expect_match(test, &(match_row){"E", "a*", "baa", 0, {0, 0}});
    CHECK_EQ_U64(test, linematch_kit_read("", "E"), LINEMATCH_GOOD);
    CHECK(test, linematch_kit_find((core_str_t){NULL, 0}, 0));
    CHECK_EQ_U64(test, linematch_kit_memory()->found[1], 0);
}

static void t_groups_say_where_they_were(ctest_t *test) {
    static const match_row rows[] = {
        {"E", "(.*)/(.*)", "a/b/c", 0, {0, 5, 0, 3, 4, 5}},
        {"E", "(a|b)*c", "xabac", 0, {1, 5, 3, 4}},
        {"E", "(a*)*b", "aab", 0, {0, 3, 0, 2}},
        {"E", "((a)|b)*", "ab", 0, {0, 2, 1, 2, 0, 1}},
        {"E", "(a?){3}", "a", 0, {0, 1, 1, 1}},
        {"E", "(a*)+", "b", 0, {0, 0, 0, 0}},
        {"E", "(a)?b", "b", 0, {0, 1, UINT32_MAX, UINT32_MAX}},
        {"E", "(x)(y)?(z)", "xz", 0, {0, 2, 0, 1, UINT32_MAX, UINT32_MAX, 1, 2}},
        {"E", "(a|ab)(c|bcd)(d*)", "abcd", 0, {0, 4, 0, 1, 1, 4, 4, 4}},
        {"E", "(x)?b|a(b)", "ab", 0, {0, 2, UINT32_MAX, UINT32_MAX, 1, 2}},
        {"G", "\\(a\\|b\\)*c", "xabac", 0, {1, 5, 3, 4}},
    };
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        expect_match(test, &rows[place]);
    }
}

static void t_ten_groups_tell_nine(ctest_t *test) {
    CHECK_EQ_U64(test, linematch_kit_read("(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)", "E"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_program()->groups, LINEMATCH_GROUPS);
    CHECK(test, linematch_kit_find(core_str_from_cstr("abcdefghij"), 0));
    CHECK_EQ_U64(test, linematch_kit_memory()->found[1], 10);
    CHECK_EQ_U64(test, linematch_kit_memory()->found[18], 8);
    CHECK_EQ_U64(test, linematch_kit_memory()->found[19], 9);
}

static void t_a_sign_beyond_ascii_is_one(ctest_t *test) {
    expect_match(test, &(match_row){"E", "(\xD0\xB6)(.)", "x\xD0\xB6\xD1\x8F", 0, {1, 5, 1, 3, 3, 5}});
    expect_match(test, &(match_row){"E", "(.)[^a]", "\xE2\x82\xAC\xF0\x9F\x98\x80", 0, {0, 7, 0, 3}});
    expect_match(test, &(match_row){"E", "\\w\\S\\D", "\xD0\xB6\xD0\xB6\xD0\xB6", 0, {0, 6}});
    expect_nothing(test, "\\W|\\s|\\d|[[:alpha:]]", "\xD0\xB6", 0);
    expect_nothing(test, "\\B", "\xD0\xB6", 0);
    expect_nothing(test, ".\\B", "\xD0\xB6", 0);
}

static void t_the_search_can_begin_later(ctest_t *test) {
    expect_match(test, &(match_row){"E", "a", "abab", 1, {2, 3}});
    expect_match(test, &(match_row){"E", "b*$", "abb", 3, {3, 3}});
    expect_nothing(test, "^b", "ab", 1);
    expect_nothing(test, "\\bb", "ab", 1);
    expect_nothing(test, "a", "a", 2);
    expect_nothing(test, "a*", "a", 2);
}

static void t_a_loop_that_died_hides_no_later_begin(ctest_t *test) {
    expect_match(test, &(match_row){"E", "(\\ba)+$", "ac a", 0, {3, 4, 3, 4}});
}

static void t_a_count_may_stop_at_its_least(ctest_t *test) {
    static const match_row rows[] = {
        {"E", "a{2,3}", "aa", 0, {0, 2}}, {"E", "a{2,}", "aa", 0, {0, 2}}, {"E", "(ab){1,3}", "abab", 0, {0, 4, 2, 4}}, {"E", "a{3}{2}", "aaaaaaa", 0, {0, 6}},
    };
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        expect_match(test, &rows[place]);
    }
    expect_nothing(test, "a{3,}", "aa", 0);
}

static void t_the_whole_line_counts_before_the_whole_word(ctest_t *test) {
    CHECK_EQ_U64(test, linematch_kit_read("a", "Ewx"), LINEMATCH_GOOD);
    CHECK(test, linematch_kit_find(core_str_from_cstr("a"), 0));
    CHECK(test, !linematch_kit_find(core_str_from_cstr("a b"), 0));
    CHECK(test, !linematch_kit_find(core_str_from_cstr("b a"), 0));
}

typedef struct sign_count {
    const char *pattern;
    uint32_t signs;
} sign_count;

static uint32_t signs_matched(void) {
    uint32_t count = 0;
    for (int sign = 0; sign < 0x80; sign++) {
        char text = (char)sign;
        count += linematch_kit_find((core_str_t){&text, 1}, 0) ? 1u : 0u;
    }
    return count;
}

static void t_every_name_has_its_signs(ctest_t *test) {
    static const sign_count rows[] = {
        {"[[:alpha:]]", 52}, {"[[:digit:]]", 10}, {"[[:upper:]]", 26}, {"[[:lower:]]", 26}, {"[[:alnum:]]", 62},
        {"[[:blank:]]", 2},  {"[[:space:]]", 6},  {"[[:xdigit:]]", 22}, {"[[:cntrl:]]", 33}, {"[[:print:]]", 95},
        {"[[:graph:]]", 94}, {"[[:punct:]]", 32}, {"\\w", 63},         {"\\W", 65},         {"\\s", 6},
        {"\\S", 122},        {"\\d", 10},         {"\\D", 118},        {".", 127},
    };
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        CHECK_EQ_U64(test, linematch_kit_read(rows[place].pattern, "E"), LINEMATCH_GOOD);
        CHECK_EQ_U64(test, signs_matched(), rows[place].signs);
    }
}

static void t_line_feeds_join_patterns(ctest_t *test) {
    expect_match(test, &(match_row){"F", "a\nbc", "xbc", 0, {1, 3}});
    expect_match(test, &(match_row){"F", "a\n", "zz", 0, {0, 0}});
    expect_match(test, &(match_row){"G", "x\nb$\nc", "ab", 0, {1, 2}});
}

static void t_rg_and_grep_read_two_signs_differently(ctest_t *test) {
    expect_match(test, &(match_row){"E", "\\d+", "a12", 0, {1, 3}});
    CHECK(test, linematch_kit_program()->digit_escape && !linematch_kit_program()->backslash_in_set);
    expect_match(test, &(match_row){"E", "\\D", "1a", 0, {1, 2}});
    CHECK(test, linematch_kit_program()->digit_escape);
    expect_match(test, &(match_row){"E", "[\\d]", "a1d", 0, {2, 3}});
    CHECK(test, linematch_kit_program()->backslash_in_set && !linematch_kit_program()->digit_escape);
    expect_match(test, &(match_row){"E", "\\w[a]", "ba", 0, {0, 2}});
    CHECK(test, !linematch_kit_program()->backslash_in_set && !linematch_kit_program()->digit_escape);
}

static void expect_prefix(ctest_t *test, const char *pattern, const char *prefix) {
    const linematch_program *program = linematch_kit_program();
    CHECK_EQ_U64(test, linematch_kit_read(pattern, "E"), LINEMATCH_GOOD);
    CHECK_EQ_MEM(test, program->prefix, program->prefix_length, prefix, strlen(prefix));
}

static void t_a_text_begins_the_search(ctest_t *test) {
    char many[LINEMATCH_PREFIX + 1];
    memset(many, 'x', LINEMATCH_PREFIX);
    many[LINEMATCH_PREFIX] = '\0';
    expect_prefix(test, "abc+", "abc");
    expect_prefix(test, "ab|c", "");
    expect_prefix(test, "^abc", "abc");
    expect_prefix(test, "x{255}", many);
    expect_prefix(test, "\xD0\xB6" "b", "\xD0\xB6" "b");
}

static void t_a_line_above_the_limit_has_no_match(ctest_t *test) {
    CHECK_EQ_U64(test, linematch_kit_read("a*", "E"), LINEMATCH_GOOD);
    CHECK(test, !linematch_kit_find((core_str_t){"a", UINT32_MAX}, 0));
}

CTEST_SUITE("linematch_match", {"the_longest_of_the_leftmost_wins", t_the_longest_of_the_leftmost_wins},
            {"an_empty_match_comes_first", t_an_empty_match_comes_first}, {"groups_say_where_they_were", t_groups_say_where_they_were},
            {"ten_groups_tell_nine", t_ten_groups_tell_nine}, {"a_sign_beyond_ascii_is_one", t_a_sign_beyond_ascii_is_one},
            {"the_search_can_begin_later", t_the_search_can_begin_later}, {"a_loop_that_died_hides_no_later_begin", t_a_loop_that_died_hides_no_later_begin},
            {"a_count_may_stop_at_its_least", t_a_count_may_stop_at_its_least},
            {"the_whole_line_counts_before_the_whole_word", t_the_whole_line_counts_before_the_whole_word},
            {"every_name_has_its_signs", t_every_name_has_its_signs}, {"line_feeds_join_patterns", t_line_feeds_join_patterns},
            {"rg_and_grep_read_two_signs_differently", t_rg_and_grep_read_two_signs_differently},
            {"a_text_begins_the_search", t_a_text_begins_the_search}, {"a_line_above_the_limit_has_no_match", t_a_line_above_the_limit_has_no_match})
