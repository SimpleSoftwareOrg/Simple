#include "ctest/ctest.h"
#include "tools/lake/command/read/tests/read_kit.h"

static void t_a_call_of_the_shell_starts(ctest_t *test) {
    CHECK_EQ_STR(test, rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"call_1\",\"name\":\"Bash\",\"input\":{\"command\":\"lane.sh make -j4 all\"}}]"),
                 "start\tcall_1@0\tmake\ta5f329aabe6b86b9\t15\t\t\n");
    CHECK_EQ_STR(test, rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"call_1\",\"name\":\"Bash\",\"input\":{\"command\":\"make -j4 all\"}}]"),
                 "start\tcall_1@0\tmake\t61c54c6171d03914\t9\t\t\n");
    CHECK_EQ_U64(test, counts_of_last()->without_digest, 0);
}

static void t_a_call_in_any_order_of_its_members_starts(ctest_t *test) {
    CHECK_EQ_STR(test,
                 rows_of("{\"message\":{\"content\":[{\"input\":{\"x\":[{\"command\":\"a\"}],\"command\":\"git log\"},\"name\":\"Bash\",\"id\":\"c-2\","
                         "\"type\":\"tool_use\"}]},\"agentId\":\"a1\",\"sessionId\":\"s-1\",\"timestamp\":\"2023-11-14T22:13:20.123Z\","
                         "\"type\":\"assistant\"}"),
                 "start\tc-2\t1700000000123\ts-1\ta1\t0\tgit log\t24ea5849c0c997ef\t6\t\t\n");
    CHECK_EQ_STR(test,
                 rows_of("{\"type\":\"assistant\",\"timestamp\":\"now\",\"message\":{\"content\":[{\"type\":\"tool_use\",\"id\":\"c\","
                         "\"name\":\"Bash\",\"input\":{\"command\":\"git log\"}}]}}"),
                 "start\tc\t\t\t\t0\tgit log\t24ea5849c0c997ef\t6\t\t\n");
}

static void t_the_background_that_was_asked_for_is_told(ctest_t *test) {
    CHECK_EQ_STR(test,
                 rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":\"ninja\",\"run_in_background\":true}}]"),
                 "start\tc@1\tninja\t54482595177116e6\t5\t\t\n");
    CHECK_EQ_STR(test,
                 rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":\"ninja\",\"run_in_background\":false}}]"),
                 "start\tc@0\tninja\t54482595177116e6\t5\t\t\n");
    CHECK_EQ_STR(test,
                 rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":\"ninja\",\"run_in_background\":\"yes\"}}]"),
                 "start\tc@\tninja\t54482595177116e6\t5\t\t\n");
}

static void t_three_calls_in_one_line_give_three_rows(ctest_t *test) {
    CHECK_EQ_STR(test,
                 rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"c1\",\"name\":\"Bash\",\"input\":{\"command\":\"ninja\",\"run_in_background\":true}},"
                               "{\"type\":\"text\",\"text\":\"ninja\"},[1],{},"
                               "{\"type\":\"tool_use\",\"id\":\"r\",\"name\":\"Read\",\"input\":{\"command\":\"ninja\"}},"
                               "{\"type\":\"tool_use\",\"id\":\"c2\",\"name\":\"Bash\",\"input\":{\"command\":\"git log\"}},"
                               "{\"type\":\"tool_use\",\"id\":\"c3\",\"name\":\"TaskStop\",\"input\":{\"task_id\":\"b7\"}}]"),
                 "start\tc1@1\tninja\t54482595177116e6\t5\t\t\nstart\tc2@0\tgit log\t24ea5849c0c997ef\t6\t\t\n"
                 "stop\tc3@\t\t\t\t\tb7\n");
    CHECK_EQ_U64(test, counts_of_last()->rows, 3);
}

static void t_only_a_line_of_an_assistant_calls(ctest_t *test) {
    static const char call[] = "[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":\"ninja\"}}]";
    CHECK_EQ_STR(test, rows_of_results(call), "");
    CHECK_EQ_STR(test, rows_in("{\"type\":\"api-request-blob\",\"message\":{\"content\":", call), "");
    CHECK_EQ_STR(test, rows_in("{\"type\":\"queue-operation\",\"message\":{\"content\":", call), "");
}

static void t_a_call_without_an_id_or_command(ctest_t *test) {
    CHECK_EQ_STR(test, rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"a b\",\"name\":\"Bash\",\"input\":{\"command\":\"ninja\"}}]"), "");
    CHECK_EQ_STR(test, rows_of_calls("[{\"type\":\"tool_use\",\"name\":\"Bash\",\"input\":{\"command\":\"ninja\"}}]"), "");
    CHECK_EQ_STR(test, rows_of_calls("[{\"type\":\"tool_use\",\"id\":\"c\",\"name\":\"Bash\",\"input\":{\"command\":7}}]"), "start\tc@0\t?\t\t\t\t\n");
    CHECK_EQ_U64(test, counts_of_last()->without_digest, 1);
}

CTEST_SUITE("command_start", {"a_call_of_the_shell_starts", t_a_call_of_the_shell_starts},
            {"a_call_in_any_order_of_its_members_starts", t_a_call_in_any_order_of_its_members_starts},
            {"the_background_that_was_asked_for_is_told", t_the_background_that_was_asked_for_is_told},
            {"three_calls_in_one_line_give_three_rows", t_three_calls_in_one_line_give_three_rows},
            {"only_a_line_of_an_assistant_calls", t_only_a_line_of_an_assistant_calls},
            {"a_call_without_an_id_or_command", t_a_call_without_an_id_or_command})
