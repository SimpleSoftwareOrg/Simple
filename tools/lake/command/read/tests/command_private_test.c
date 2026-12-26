#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/command/read/tests/read_kit.h"

enum { LONG_LINE_BYTES = COMMAND_TEXT_BYTES + 1024 };

static char long_line[LONG_LINE_BYTES];

static const char *result_of_letters(size_t letters, const char *members) {
    core_buf_t line;
    size_t index;
    if (!core_buf_init(&line, long_line, sizeof long_line)) return "no buffer";
    core_buf_put_str(&line, core_str_from_cstr("[{\"type\":\"tool_result\",\"tool_use_id\":\"c\",\"content\":[{\"type\":\"text\",\"text\":\""));
    for (index = 0; index < letters; index++) core_buf_put_char(&line, 'A');
    core_buf_put_str(&line, core_str_from_cstr("\"}"));
    core_buf_put_str(&line, core_str_from_cstr(members));
    return core_buf_overflow(&line) ? "too long" : rows_of_results(long_line);
}

static const char *end_of(const char *row) {
    static const char start[] = "end\tc@\t\t";
    return strncmp(row, start, sizeof start - 1) == 0 ? row + sizeof start - 1 : row;
}

static void t_two_parts_have_the_digest_of_both(ctest_t *test) {
    CHECK_EQ_STR(test, end_of(rows_of_results("[{\"type\":\"tool_result\",\"tool_use_id\":\"c\",\"content\":[{\"type\":\"text\",\"text\":\"one\"},"
                                              "{\"text\":\"two\",\"type\":\"text\"}]}]")),
                 "25b6746d5172ed63\t6\t0\t\n");
    CHECK_EQ_U64(test, counts_of_last()->without_digest, 0);
}

static void t_an_answer_with_something_else_than_text_has_no_digest(ctest_t *test) {
    static const char *const contents[] = {
        "[{\"type\":\"text\",\"text\":\"one\"},{\"type\":\"image\",\"source\":{\"data\":\"AAAA\",\"type\":\"base64\"}}]", "[\"one\"]", "[[]]",
        "[{\"type\":\"document\",\"text\":\"one\"}]", "[{\"type\":\"text\",\"text\":{}}]", "null", "{\"type\":\"text\",\"text\":\"one\"}",
    };
    size_t index;
    for (index = 0; index < sizeof contents / sizeof contents[0]; index++) {
        core_buf_t line;
        CHECK(test, core_buf_init(&line, long_line, sizeof long_line));
        core_buf_put_str(&line, core_str_from_cstr("[{\"type\":\"tool_result\",\"tool_use_id\":\"c\",\"content\":"));
        core_buf_put_str(&line, core_str_from_cstr(contents[index]));
        core_buf_put_str(&line, core_str_from_cstr("}]"));
        CHECK_EQ_STR(test, end_of(rows_of_results(long_line)), "\t\t0\t\n");
        CHECK_EQ_U64(test, counts_of_last()->without_digest, 1);
    }
}

static void t_an_answer_above_the_limit_has_no_digest(ctest_t *test) {
    CHECK_EQ_STR(test, end_of(result_of_letters(COMMAND_TEXT_BYTES, "]}]")), "156c38442089c132\t65536\t0\t\n");
    CHECK_EQ_U64(test, counts_of_last()->without_digest, 0);
    CHECK_EQ_STR(test, end_of(result_of_letters(COMMAND_TEXT_BYTES + 1, "]}]")), "\t\t0\t\n");
    CHECK_EQ_U64(test, counts_of_last()->without_digest, 1);
    CHECK_EQ_STR(test, end_of(result_of_letters(COMMAND_TEXT_BYTES, ",{\"type\":\"text\",\"text\":\"-\"}]}]")), "156c38442089c132\t65536\t0\t\n");
    CHECK_EQ_STR(test, end_of(result_of_letters(COMMAND_TEXT_BYTES, ",{\"type\":\"text\",\"text\":\"A\"}]}]")), "\t\t0\t\n");
    CHECK_EQ_STR(test, end_of(result_of_letters(COMMAND_TEXT_BYTES + 1, "],\"is_error\":true}]")), "\t\t\t\n");
}

static void t_a_command_above_the_limit_has_no_kind(ctest_t *test) {
    core_buf_t line;
    size_t index;
    CHECK(test, core_buf_init(&line, long_line, sizeof long_line));
    core_buf_put_str(&line, core_str_from_cstr("[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":\""));
    for (index = 0; index <= COMMAND_TEXT_BYTES; index++) core_buf_put_char(&line, 'A');
    core_buf_put_str(&line, core_str_from_cstr("\"}}]"));
    CHECK_EQ_STR(test, rows_of_calls(long_line), "start\tc@0\t?\t\t\t\t\n");
    CHECK_EQ_U64(test, counts_of_last()->without_digest, 1);
}

static void t_marker_words_appear_in_no_row(ctest_t *test) {
    static const char *const lines[] = {
        ("{\"type\":\"assistant\",\"cwd\":\"/marker\",\"sessionId\":\"marker s\",\"agentId\":\"/marker\",\"timestamp\":\"marker\",\"message\":{\"content\":["
        "{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":\"cd /marker; make marker > marker\",\"description\":\"marker\"}},"
        "{\"type\":\"tool_use\",\"id\":\"d\",\"name\":\"TaskStop\",\"input\":{\"task_id\":\"marker/7\"}}]}}"),
        ("{\"type\":\"user\",\"cwd\":\"/marker\",\"toolUseResult\":{\"stdout\":\"marker\"},\"message\":{\"content\":["
        "{\"type\":\"tool_result\",\"tool_use_id\":\"c\",\"content\":\"marker\"},"
        "{\"type\":\"tool_result\",\"tool_use_id\":\"d\",\"is_error\":true,\"content\":\"Exit code marker\"},"
        "{\"type\":\"tool_result\",\"tool_use_id\":\"e\",\"content\":\"Command running in background with ID: marker marker. Output\"}]}}"),
        ("{\"type\":\"queue-operation\",\"content\":\"<task-notification><task-id>marker</task-id><tool-use-id>c</tool-use-id>"
        "<status>marker</status><summary>marker \\\"marker\\\" exit code marker</summary>\"}"),
    };
    size_t index;
    for (index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        const char *rows = rows_of(lines[index]);
        CHECK(test, rows[0] != '\0' && strstr(rows, "marker") == NULL);
        if (strstr(rows, "marker") != NULL) CHECK_EQ_STR(test, rows, lines[index]);
    }
}

CTEST_SUITE("command_private", {"two_parts_have_the_digest_of_both", t_two_parts_have_the_digest_of_both},
            {"an_answer_with_something_else_than_text_has_no_digest", t_an_answer_with_something_else_than_text_has_no_digest},
            {"an_answer_above_the_limit_has_no_digest", t_an_answer_above_the_limit_has_no_digest},
            {"a_command_above_the_limit_has_no_kind", t_a_command_above_the_limit_has_no_kind},
            {"marker_words_appear_in_no_row", t_marker_words_appear_in_no_row})
