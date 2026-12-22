#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_output/run_output.h"

static unsigned char buffer[RUN_OUTPUT_TEXT_MAX];
static char input[RUN_OUTPUT_LINE_MAX * 2];
static char expected[RUN_OUTPUT_LINE_MAX * 2];
static run_output_text text;

static uint32_t clean(const char *bytes, size_t len) {
    run_output_text_start(&text, buffer, sizeof buffer);
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] == '\n') {
            run_output_text_end(&text, false);
        } else {
            run_output_text_byte(&text, (uint8_t)bytes[index]);
        }
    }
    return text.used;
}

static bool cleans_n(const char *bytes, size_t len, const char *want, size_t want_len) {
    return clean(bytes, len) == want_len && memcmp(buffer, want, want_len) == 0;
}

static bool cleans(const char *bytes, const char *want) {
    return cleans_n(bytes, strlen(bytes), want, strlen(want));
}

static void t_plain_text_passes(ctest_t *test) {
    CHECK(test, cleans("hello world\n", "hello world\n"));
    CHECK(test, cleans("a\tb\n", "a\tb\n"));
    CHECK(test, cleans("x\n\ny\n", "x\n\ny\n"));
}

static void t_invalid_utf8_is_replaced(ctest_t *test) {
    CHECK(test, cleans("a\xff" "b\n", "a\xef\xbf\xbd" "b\n"));
    CHECK(test, cleans("\xc0\xaf" "\n", "\xef\xbf\xbd\xef\xbf\xbd" "\n"));
    CHECK(test, cleans("\xed\xa0\x80" "\n", "\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd" "\n"));
    CHECK(test, cleans("\xe2\x82" "\n", "\xef\xbf\xbd" "\n"));
    CHECK(test, cleans("\xe2\x82" "A\n", "\xef\xbf\xbd" "A\n"));
    CHECK(test, cleans("\xf0\x9f\x98\x80" "\n", "\xf0\x9f\x98\x80" "\n"));
    CHECK(test, cleans("\xf4\x90\x80\x80" "\n", "\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd" "\n"));
    CHECK(test, cleans("\xe2\x82\xac" "\n", "\xe2\x82\xac" "\n"));
}

static void t_controls_are_replaced_and_colours_stripped(ctest_t *test) {
    CHECK(test, cleans("\x1b[31mred\x1b[0m \x1b[1;32mgreen\x1b[m\n", "red green\n"));
    CHECK(test, cleans("a\r\n", "a\n"));
    CHECK(test, cleans("\x01" "x\x7f" "y\n", "\xef\xbf\xbd" "x\xef\xbf\xbd" "y\n"));
    CHECK(test, cleans("a\x1b" "\n", "a\n"));
    CHECK(test, cleans("\x1b" "7a\n", "a\n"));
}

static void t_long_lines_are_cut_with_a_mark(ctest_t *test) {
    memset(input, 'a', RUN_OUTPUT_LINE_MAX + 1);
    input[RUN_OUTPUT_LINE_MAX + 1] = '\n';
    memset(expected, 'a', RUN_OUTPUT_LINE_MAX);
    memcpy(expected + RUN_OUTPUT_LINE_MAX, "\xe2\x80\xa6" "\n", 4);
    CHECK(test, cleans_n(input, RUN_OUTPUT_LINE_MAX + 2, expected, RUN_OUTPUT_LINE_MAX + 4));
    input[RUN_OUTPUT_LINE_MAX] = '\n';
    expected[RUN_OUTPUT_LINE_MAX] = '\n';
    CHECK(test, cleans_n(input, RUN_OUTPUT_LINE_MAX + 1, expected, RUN_OUTPUT_LINE_MAX + 1));
    memcpy(input + RUN_OUTPUT_LINE_MAX - 1, "\xe2\x82\xac" "\n", 4);
    memcpy(expected + RUN_OUTPUT_LINE_MAX - 1, "\xe2\x80\xa6" "\n", 4);
    CHECK(test, cleans_n(input, RUN_OUTPUT_LINE_MAX + 3, expected, RUN_OUTPUT_LINE_MAX + 3));
}

static void t_a_cut_line_gets_a_mark(ctest_t *test) {
    run_output_text_start(&text, buffer, sizeof buffer);
    run_output_text_byte(&text, 'a');
    run_output_text_byte(&text, 'b');
    run_output_text_end(&text, true);
    CHECK_EQ_U64(test, text.used, 6u);
    CHECK(test, memcmp(buffer, "ab\xe2\x80\xa6" "\n", 6) == 0);
}

static void t_forty_eight_long_lines_fill_the_budget(ctest_t *test) {
    run_output_text_start(&text, buffer, sizeof buffer);
    for (uint32_t line = 0; line < RUN_OUTPUT_LINES_MAX; line++) {
        for (uint32_t column = 0; column < 2000u; column++) run_output_text_byte(&text, 'z');
        run_output_text_end(&text, false);
    }
    CHECK_EQ_U64(test, text.used, RUN_OUTPUT_TEXT_MAX);
    CHECK_EQ_U64(test, buffer[RUN_OUTPUT_TEXT_MAX - 1], '\n');
    CHECK_EQ_U64(test, buffer[RUN_OUTPUT_LINE_MAX], 0xe2u);
}

static void t_no_buffer_writes_nothing(ctest_t *test) {
    run_output_text_start(&text, NULL, 100u);
    run_output_text_byte(&text, 'a');
    run_output_text_end(&text, true);
    CHECK_EQ_U64(test, text.used, 0u);
    CHECK_EQ_U64(test, text.cap, 0u);
}

CTEST_SUITE("run_output_text",
            {"plain_text_passes", t_plain_text_passes},
            {"invalid_utf8_is_replaced", t_invalid_utf8_is_replaced},
            {"controls_are_replaced_and_colours_stripped", t_controls_are_replaced_and_colours_stripped},
            {"long_lines_are_cut_with_a_mark", t_long_lines_are_cut_with_a_mark},
            {"a_cut_line_gets_a_mark", t_a_cut_line_gets_a_mark},
            {"forty_eight_long_lines_fill_the_budget", t_forty_eight_long_lines_fill_the_budget},
            {"no_buffer_writes_nothing", t_no_buffer_writes_nothing})
