#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/command/read/command_read.h"

static const char call_line[] =
    "{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":\"make\"}}]}}\n";
static const char call_row[] = "start\tc\t\t\t\t0\tmake\td05aa2a15fb3c40e\t4\t\t\n";

enum { CALL_BYTES = sizeof call_line - 1, ROW_BYTES = sizeof call_row - 1 };

static const command_words no_names = {NULL, 0};
static command_rows rows;
static char written[1024];
static size_t written_length;
static size_t written_limit;
static char longest[COMMAND_LINE_BYTES + 1024];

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
    command_rows_start(&rows, &no_names, collect, NULL);
    for (position = 0; position < length; position += piece) {
        const core_str_t bytes = {text + position, length - position < piece ? length - position : piece};
        if (!command_rows_feed(&rows, bytes)) return false;
    }
    return command_rows_end(&rows);
}

static size_t append(size_t length, const char *text) {
    const size_t bytes = strlen(text);
    memcpy(longest + length, text, bytes);
    return length + bytes;
}

static void check_calls(ctest_t *test, size_t count) {
    size_t index;
    CHECK_EQ_U64(test, written_length, count * ROW_BYTES);
    for (index = 0; index < count; index++) CHECK_EQ_MEM(test, written + index * ROW_BYTES, ROW_BYTES, call_row, ROW_BYTES);
}

static void t_pieces_of_any_length_give_the_same_rows(ctest_t *test) {
    const size_t length = append(append(append(0, call_line), "{\"type\":\"user\"}\n{\"open\":\n"), call_line) - 1;
    size_t piece;
    written_limit = sizeof written - 1;
    for (piece = 1; piece <= length; piece++) {
        CHECK(test, run(longest, length, piece));
        check_calls(test, 2);
    }
    CHECK_EQ_U64(test, rows.reading.counts.lines, 4);
    CHECK_EQ_U64(test, rows.reading.counts.rows, 2);
    CHECK_EQ_U64(test, rows.reading.counts.malformed, 1);
}

static void t_a_line_above_the_limit_is_counted_and_passed_over(ctest_t *test) {
    size_t length;
    written_limit = sizeof written - 1;
    for (length = COMMAND_LINE_BYTES; length <= COMMAND_LINE_BYTES + 1; length++) {
        memset(longest, ' ', sizeof longest);
        memcpy(longest, call_line, CALL_BYTES - 1);
        longest[length] = '\n';
        CHECK(test, run(longest, append(length + 1, call_line), 65536));
        check_calls(test, length == COMMAND_LINE_BYTES ? 2 : 1);
        CHECK_EQ_U64(test, rows.reading.counts.too_long, length - COMMAND_LINE_BYTES);
        CHECK_EQ_U64(test, rows.reading.counts.malformed, 0);
    }
}

static void t_a_line_with_too_many_rows_gives_none(ctest_t *test) {
    const size_t row_bytes = strlen("stop\tc\t\t\t\t\t\t\t\t\t\n");
    size_t length = append(0, "{\"type\":\"assistant\",\"message\":{\"content\":[1");
    size_t index;
    written_limit = sizeof written - 1;
    for (index = 0; index <= COMMAND_ROWS_BYTES / row_bytes; index++) {
        length = append(length, ",{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"TaskStop\"}");
    }
    CHECK(test, run(longest, append(append(length, "]}}\n"), call_line), 4096));
    check_calls(test, 1);
    CHECK_EQ_U64(test, rows.reading.counts.too_long, 1);
    CHECK_EQ_U64(test, rows.reading.counts.rows, 1);
}

static void t_a_failing_output_is_told(ctest_t *test) {
    const size_t length = append(append(0, call_line), call_line);
    written_limit = ROW_BYTES;
    CHECK(test, run(longest, CALL_BYTES, 64));
    CHECK(test, !run(longest, length, 64));
    CHECK(test, !run(longest, length - 1, 64));
}

CTEST_SUITE("command_rows", {"pieces_of_any_length_give_the_same_rows", t_pieces_of_any_length_give_the_same_rows},
            {"a_line_above_the_limit_is_counted_and_passed_over", t_a_line_above_the_limit_is_counted_and_passed_over},
            {"a_line_with_too_many_rows_gives_none", t_a_line_with_too_many_rows_gives_none},
            {"a_failing_output_is_told", t_a_failing_output_is_told})
