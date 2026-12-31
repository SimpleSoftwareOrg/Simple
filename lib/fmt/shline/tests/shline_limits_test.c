#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/shline/tests/shline_dump.h"

enum { MANY = SHLINE_BYTES + 1 };

static shline line;
static char source[MANY];

static shline_answer reads(size_t len) {
    memset(&line, 0x5A, sizeof line);
    return shline_read(&line, (core_str_t){source, len});
}

static size_t repeat(size_t used, const char *text, size_t times) {
    size_t len = strlen(text);
    for (size_t turn = 0; turn < times; turn++) {
        memcpy(source + used, text, len);
        used += len;
    }
    return used;
}

static size_t nested(const char *before, const char *open, const char *close, size_t times) {
    size_t used = repeat(0, before, 1);
    used = repeat(used, open, times);
    used = repeat(used, "a", 1);
    return repeat(used, close, times);
}

static void expect_too_large(ctest_t *test, size_t len) {
    CHECK_EQ_U64(test, reads(len), SHLINE_NOT_OURS);
    CHECK_EQ_U64(test, line.reason, SHLINE_TOO_LARGE);
    CHECK(test, shline_dump_empty(&line));
}

static void expect_read(ctest_t *test, size_t len) {
    CHECK_EQ_U64(test, reads(len), SHLINE_READ);
    CHECK(test, shline_dump_whole(&line));
}

static void t_the_longest_text_is_read(ctest_t *test) {
    memset(source, 'a', sizeof source);
    expect_read(test, SHLINE_BYTES);
    CHECK_EQ_U64(test, shline_text(&line, line.count - 1u).len, SHLINE_BYTES);
    expect_too_large(test, SHLINE_BYTES + 1);
    CHECK_EQ_U64(test, line.place, SHLINE_BYTES);
}

static void t_the_most_steps_are_read(ctest_t *test) {
    size_t used = repeat(0, "X= ", 1);
    used = repeat(used, "a ", 254);
    expect_read(test, used);
    CHECK_EQ_U64(test, line.count, SHLINE_NODES);
    expect_too_large(test, repeat(used, ">b", 1));
    CHECK_EQ_U64(test, line.place, used + 1u);
}

static void t_a_body_needs_a_step_too(ctest_t *test) {
    size_t used = repeat(0, "a ", 254);
    expect_read(test, used);
    used = repeat(used, "<<E\nE\n", 1);
    expect_too_large(test, used);
}

static void t_a_heredoc_mark_fills_the_last_node(ctest_t *test) {
    size_t used = repeat(0, "X= ", 1);
    used = repeat(used, "a ", 253);
    used = repeat(used, "<<E\nE\n", 1);
    expect_read(test, used);
    CHECK_EQ_U64(test, line.count, SHLINE_NODES);
}

static void t_the_deepest_forms_are_read(ctest_t *test) {
    expect_read(test, nested("", "( ", ")", SHLINE_DEPTH));
    expect_too_large(test, nested("", "( ", ")", SHLINE_DEPTH + 1));
    CHECK_EQ_U64(test, line.place, 2 * SHLINE_DEPTH);
    expect_read(test, nested("b ", "{c,", "}", SHLINE_DEPTH));
    expect_too_large(test, nested("b ", "{c,", "}", SHLINE_DEPTH + 1));
    expect_too_large(test, repeat(nested("(b ", "{c,", "}", SHLINE_DEPTH), ")", 1));
    expect_read(test, repeat(nested("(b ", "{c,", "}", SHLINE_DEPTH - 1), ")", 1));
    expect_too_large(test, nested("b ", "{", "}", SHLINE_DEPTH + 1));
    expect_read(test, nested("b ", "{", "}", SHLINE_DEPTH));
}

static void t_searching_ahead_has_an_end(ctest_t *test) {
    expect_read(test, repeat(repeat(0, "a ", 1), "{", 500));
    expect_too_large(test, repeat(repeat(0, "a ", 1), "{", 60000));
    expect_too_large(test, repeat(repeat(0, "a ", 1), "[!", 30000));
    expect_read(test, repeat(repeat(0, "a ", 1), "{}", 300));
    expect_too_large(test, repeat(repeat(0, "a ", 1), "{}", 30000));
}

static void t_a_zero_byte_is_not_ours(ctest_t *test) {
    size_t used = repeat(0, "a bc", 1);
    source[3] = '\0';
    CHECK_EQ_U64(test, reads(used), SHLINE_NOT_OURS);
    CHECK_EQ_U64(test, line.reason, SHLINE_OTHER_FORM);
    CHECK_EQ_U64(test, line.place, 3);
    CHECK(test, shline_dump_empty(&line));
}

CTEST_SUITE("shline_limits", {"the_longest_text_is_read", t_the_longest_text_is_read}, {"the_most_steps_are_read", t_the_most_steps_are_read},
            {"a_body_needs_a_step_too", t_a_body_needs_a_step_too}, {"a_heredoc_mark_fills_the_last_node", t_a_heredoc_mark_fills_the_last_node},
            {"the_deepest_forms_are_read", t_the_deepest_forms_are_read},
            {"searching_ahead_has_an_end", t_searching_ahead_has_an_end}, {"a_zero_byte_is_not_ours", t_a_zero_byte_is_not_ours})
