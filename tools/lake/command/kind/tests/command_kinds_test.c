#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/command/kind/command_kind.h"

static const command_words no_names = {NULL, 0};
static command_kinds kinds;
static char written[1024];
static size_t written_length;
static size_t written_limit;
static char longest[2 * COMMAND_TEXT_BYTES];

static bool collect(void *context, const char *text, size_t length) {
    (void)context;
    if (length > written_limit - written_length) return false;
    memcpy(written + written_length, text, length);
    written_length += length;
    written[written_length] = '\0';
    return true;
}

static bool run(const char *text, size_t length, size_t piece) {
    size_t position;
    written_length = 0;
    written[0] = '\0';
    command_kinds_start(&kinds, &no_names, collect, NULL);
    for (position = 0; position < length; position += piece) {
        const core_str_t bytes = {text + position, length - position < piece ? length - position : piece};
        if (!command_kinds_feed(&kinds, bytes)) return false;
    }
    return command_kinds_end(&kinds);
}

static void t_each_line_gives_one_line(ctest_t *test) {
    static const char lines[] = "make\n\ngit log\ncat <<END\nEND\n'open\nlast line";
    size_t piece;
    written_limit = sizeof written - 1;
    for (piece = 1; piece <= sizeof lines; piece++) {
        CHECK(test, run(lines, sizeof lines - 1, piece));
        CHECK_EQ_STR(test, written, "make\n?\ngit log\ncat\nEND\n?\nlast\n");
    }
}

static void t_no_line_gives_no_line(ctest_t *test) {
    written_limit = sizeof written - 1;
    CHECK(test, run("", 0, 1));
    CHECK_EQ_STR(test, written, "");
}

static void t_a_line_too_long_gives_one_question_mark(ctest_t *test) {
    size_t length;
    written_limit = sizeof written - 1;
    for (length = COMMAND_TEXT_BYTES; length < COMMAND_TEXT_BYTES + 3; length++) {
        memset(longest, ' ', sizeof longest);
        memcpy(longest, "make", 4);
        memcpy(longest + length, "\nninja\n", 7);
        CHECK(test, run(longest, length + 7, 4096));
        CHECK_EQ_STR(test, written, length == COMMAND_TEXT_BYTES ? "make\nninja\n" : "?\nninja\n");
    }
}

static void t_a_failing_output_is_told(ctest_t *test) {
    written_limit = 7;
    CHECK(test, !run("make\nninja\n", 11, 64));
    CHECK(test, !run("make\nninja", 10, 64));
    CHECK(test, run("make", 4, 64));
}

CTEST_SUITE("command_kinds", {"each_line_gives_one_line", t_each_line_gives_one_line},
            {"no_line_gives_no_line", t_no_line_gives_no_line},
            {"a_line_too_long_gives_one_question_mark", t_a_line_too_long_gives_one_question_mark},
            {"a_failing_output_is_told", t_a_failing_output_is_told})
