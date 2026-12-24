#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/command/read/tests/read_kit.h"

static const char *result(const char *text, const char *members) {
    static char line[1024];
    core_buf_t written;
    if (!core_buf_init(&written, line, sizeof line)) return "no buffer";
    core_buf_put_str(&written, core_str_from_cstr("[{\"tool_use_id\":\"c\",\"type\":\"tool_result\",\"content\":"));
    core_buf_put_str(&written, core_str_from_cstr(text));
    core_buf_put_str(&written, core_str_from_cstr(members));
    core_buf_put_str(&written, core_str_from_cstr("}]"));
    return core_buf_overflow(&written) ? "too long" : rows_of_results(line);
}

static void t_an_answer_ends_with_its_exit(ctest_t *test) {
    CHECK_EQ_STR(test, result("\"all done\"", ",\"is_error\":false"), "end\tc@\t\t805071e21c6a0d05\t7\t0\t\n");
    CHECK_EQ_STR(test, result("\"all done\"", ""), "end\tc@\t\t805071e21c6a0d05\t7\t0\t\n");
    CHECK_EQ_STR(test, result("\"Exit code 2\\nno rule\"", ",\"is_error\":true"), "end\tc@\t\tf2b18fa9287fa60f\t15\t2\t\n");
    CHECK_EQ_STR(test, result("\"Exit code 2\\nno rule\"", ",\"is_error\":false"), "end\tc@\t\tf2b18fa9287fa60f\t15\t0\t\n");
    CHECK_EQ_STR(test, result("\"\"", ""), "end\tc@\t\te3b0c44298fc1c14\t0\t0\t\n");
}

static void t_a_refused_call_ends_with_error(ctest_t *test) {
    CHECK_EQ_STR(test, result("\"Permission denied\"", ",\"is_error\":true"), "end\tc@\t\t6bfcf198fd0dcf2e\t16\terror\t\n");
    CHECK(test, strstr(result("\"Exit code 2 or 3\"", ",\"is_error\":true"), "\terror\t\n") != NULL);
    CHECK(test, strstr(result("\"Exit code 12345678901\"", ",\"is_error\":true"), "\terror\t\n") != NULL);
    CHECK(test, strstr(result("\"Exit code 137\"", ",\"is_error\":true"), "\t137\t\n") != NULL);
}

static void t_a_result_that_names_a_background_task_moves(ctest_t *test) {
    static const char row[] = "moved\tc@\t\t\t\t\tb7x\n";
    CHECK_EQ_STR(test, result("\"Command running in background with ID: b7x. Output is being written to: /a\"", ""), row);
    CHECK_EQ_STR(test, result("\"Command was moved to the background (ID: b7x) after running for 180s. Output\"", ""), row);
    CHECK_EQ_STR(test, result("\"Command was manually backgrounded by user with ID: b7x. Output\"", ""), row);
    CHECK_EQ_STR(test, result("[{\"type\":\"text\",\"text\":\"Command did not complete within its 120s timeout and was moved to the background "
                              "(ID: b7x). Output\"}]", ""), row);
}

static void t_a_command_that_moves_after_some_output_moves(ctest_t *test) {
    static const char row[] = "moved\tc@\t\t\t\t\tb7x\n";
    CHECK_EQ_STR(test, result("\"one\\ntwo\\nCommand did not complete within its 120s timeout and was moved to the background (ID: b7x). Output\"", ""),
                 row);
    CHECK_EQ_STR(test, result("\"one\\nCommand was moved to the background (ID: b7x) after running for 180s. Output\"", ",\"is_error\":false"), row);
    CHECK_EQ_STR(test, result("\"one\\nCommand was moved to the background (ID: b7x) after 180s. Output\\nSession cwd remains /a\"", ""), row);
    CHECK_EQ_STR(test, result("\"\\nCommand was manually backgrounded by user with ID: b7x. Output\"", ""), row);
}

static void t_a_sentence_in_the_middle_of_an_answer_moves_nothing(ctest_t *test) {
    static const char end[] = "end\tc";
    CHECK(test, strstr(result("\"one\\nCommand running in background with ID: b7x. Output\\ntwo\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"one\\nCommand running in background with ID: b7x. Output\\n\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"one\\nCommand running in background with ID: b7x. Output\\ntwo\\nSession cwd remains /a\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"one\\nx Command running in background with ID: b7x. Output\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"one\\nCommand running in background with ID: b7x\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"one\\nCommand running in background with ID: b7x. Output\"", ",\"is_error\":true"), "\terror\t\n") != NULL);
}

static void t_a_sentence_about_a_task_must_begin_its_line(ctest_t *test) {
    static const char end[] = "end\tc";
    CHECK(test, strstr(result("\"x Command running in background with ID: b7x. Output\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"Command running in background with ID: b7x\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"Command running in background with ID: /b7x. Output\"", ""), end) != NULL);
    CHECK(test, strstr(result("\"Command running in background with ID: b7x. Output\"", ",\"is_error\":true"), "\terror\t\n") != NULL);
    CHECK(test, strstr(result("[{\"type\":\"image\"},{\"type\":\"text\",\"text\":\"Command running in background with ID: b7x. Output\"}]", ""),
                       end) != NULL);
}

static const char *rows_of_queue(const char *content) {
    static char line[2048];
    core_buf_t written;
    if (!core_buf_init(&written, line, sizeof line)) return "no buffer";
    core_buf_put_str(&written, core_str_from_cstr("{\"type\":\"queue-operation\",\"operation\":\"enqueue\",\"sessionId\":\"s-1\",\"content\":"));
    core_buf_put_str(&written, core_str_from_cstr(content));
    core_buf_put_str(&written, core_str_from_cstr(",\"timestamp\":\"2023-11-14T22:13:20.123Z\"}"));
    return core_buf_overflow(&written) ? "too long" : rows_of(line);
}

static void t_a_notice_ends_its_command(ctest_t *test) {
    static const char done[] = "<status>completed</status>\\n<summary>Background command \\\"x (exit code 5)\\\" completed (exit code 0)</summary>\"";
    static const char failed[] = "<status>failed</status>\\n<summary>Background command \\\"x\\\" failed with exit code 137</summary>\"";
    static const char nothing_found[] = "<status>completed</status><summary>\\\"x\\\" completed (exit code 1: No matches found)</summary>\"}]";
    static const char killed[] = "<status>killed</status>\\n<summary>\\\"exit code 3\\\" was stopped</summary>exit code 4\"";
    CHECK_EQ_STR(test, rows_of_queue(notice_of("\"", done)), "end\tc\t1700000000123\ts-1\t\t\t\t\t\t0\t\n");
    CHECK_EQ_STR(test, rows_of_results(notice_of("\"", failed)), "end\tc@\t\t\t\t137\t\n");
    CHECK_EQ_STR(test, rows_of_results(notice_of("[{\"type\":\"text\",\"text\":\"", nothing_found)), "end\tc@\t\t\t\t1\t\n");
    CHECK_EQ_STR(test, rows_of_results(notice_of("\"", killed)), "end\tc@\t\t\t\t\t\n");
}

static void t_a_notice_without_a_state_or_call_ends_nothing(ctest_t *test) {
    static const char waits[] = "<summary>it waits for an answer <status>completed</status></summary>\"";
    CHECK_EQ_STR(test, rows_of_results(notice_of("\"", waits)), "");
    CHECK_EQ_STR(test, rows_of_results("\"<task-notification><task-id>b7</task-id><status>completed</status><summary>"
                                       "<tool-use-id>c</tool-use-id></summary>\""), "");
}

static void t_a_notice_quoted_in_an_answer_ends_nothing(ctest_t *test) {
    static const char done[] = "<status>completed</status><summary>\\\"x\\\" completed (exit code 0)</summary>\"";
    static const char answer[] = "[{\"type\":\"tool_result\",\"content\":[{\"type\":\"text\",\"text\":\"";
    CHECK_EQ_STR(test, rows_of_results(notice_of("\"", done)), "end\tc@\t\t\t\t0\t\n");
    CHECK_EQ_STR(test, rows_of_results(notice_of("\"I saw ", done)), "");
    CHECK_EQ_STR(test, rows_of_queue(notice_of("\"I saw ", done)), "");
    CHECK_EQ_STR(test, rows_of_calls(notice_of("\"", done)), "");
    CHECK_EQ_STR(test, rows_in("{\"type\":\"attachment\",\"message\":{\"content\":", notice_of("\"", done)), "");
    CHECK_EQ_STR(test, rows_of_results(notice_of(answer, "<status>completed</status>\"}]}]")), "");
}

static void t_a_stop_that_worked_and_one_that_did_not(ctest_t *test) {
    CHECK_EQ_STR(test, rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"TaskStop\",\"input\":{\"task_id\":\"b7\"}}]"),
                 "stop\tc@\t\t\t\t\tb7\n");
    CHECK_EQ_STR(test, result("\"stopped b7\"", ""), "end\tc@\t\t510a7bfa16043a65\t9\t0\t\n");
    CHECK_EQ_STR(test, result("\"No task found with ID: b7\"", ",\"is_error\":true"), "end\tc@\t\te112113ed5d2582a\t19\terror\t\n");
}

CTEST_SUITE("command_end", {"an_answer_ends_with_its_exit", t_an_answer_ends_with_its_exit},
            {"a_refused_call_ends_with_error", t_a_refused_call_ends_with_error},
            {"a_result_that_names_a_background_task_moves", t_a_result_that_names_a_background_task_moves},
            {"a_command_that_moves_after_some_output_moves", t_a_command_that_moves_after_some_output_moves},
            {"a_sentence_in_the_middle_of_an_answer_moves_nothing", t_a_sentence_in_the_middle_of_an_answer_moves_nothing},
            {"a_sentence_about_a_task_must_begin_its_line", t_a_sentence_about_a_task_must_begin_its_line},
            {"a_notice_ends_its_command", t_a_notice_ends_its_command},
            {"a_notice_without_a_state_or_call_ends_nothing", t_a_notice_without_a_state_or_call_ends_nothing},
            {"a_notice_quoted_in_an_answer_ends_nothing", t_a_notice_quoted_in_an_answer_ends_nothing},
            {"a_stop_that_worked_and_one_that_did_not", t_a_stop_that_worked_and_one_that_did_not})
