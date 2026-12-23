#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/agent/agent.h"

static agent_scan agy_scan;

static agent_line agy_scan_line(const char *text) {
    agent_input input = {.bytes = (const unsigned char *)text, .len = strlen(text), .chunk = 0u, .offset = 0u};
    agent_line line;
    agent_begin(&agy_scan);
    (void)agent_feed(&agy_scan, &input, &line);
    return line;
}

static bool agy_line_is_quiet(const char *text) {
    agent_line line = agy_scan_line(text);
    return line.kind == AGENT_LINE_QUIET && line.has_text == 0u && line.error == AGENT_ERROR_NONE;
}

static void t_agy_answer_reads_tokens_and_text(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"step_index\":1,\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"text_delta\":\"at it.\",\"duration_seconds\":1.5,\"usage\":{\"input_tokens\":11779,\"output_tokens\":85,"
        "\"thinking_tokens\":58,\"cache_read_tokens\":7,\"total_tokens\":11864}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ANSWER);
    CHECK_EQ_U64(test, AGENT_LINE_ANSWER, 8u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 11779u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_OUTPUT], 85u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_REASONING], 58u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 7u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_WRITE], 0u);
    CHECK_EQ_U64(test, line.has_text, 1u);
    CHECK_EQ_U64(test, line.has_cost, 0u);
    CHECK_EQ_U64(test, line.cost_micro, 0u);
}

static void t_agy_answer_text_and_cost(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"part\":{\"cost\":1.25}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ANSWER);
    CHECK_EQ_U64(test, line.has_text, 0u);
    CHECK_EQ_U64(test, line.has_cost, 0u);
    CHECK_EQ_U64(test, line.cost_micro, 0u);
    line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"text_delta\":\"\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ANSWER);
    CHECK_EQ_U64(test, line.has_text, 0u);
}

static void t_agy_tool_and_state(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"step_index\":2,\"state\":\"DONE\",\"step_type\":\"tool\","
        "\"tool_name\":\"read_file\",\"tool_info\":{\"name\":\"read_file\",\"output\":\"23 lines\"}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TOOL);
    CHECK_EQ_STR(test, line.tool, "read_file");
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_COMPLETED);
    line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"step_index\":2,\"state\":\"ERROR\",\"step_type\":\"tool\","
        "\"tool_name\":\"run_command\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TOOL);
    CHECK_EQ_STR(test, line.tool, "run_command");
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_ERROR);
}

static void t_agy_quiet_lines(ctest_t *test) {
    CHECK_EQ_U64(test, AGENT_LINE_QUIET, 9u);
    CHECK(test, agy_line_is_quiet("{\"event\":\"init\",\"conversation_id\":\"c1\",\"init\":{\"model\":\"m\"}}\n"));
    CHECK(test, agy_line_is_quiet(
                    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":0,\"state\":\"DONE\","
                    "\"step_type\":\"user_input\"}}\n"));
    CHECK(test, agy_line_is_quiet(
                    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":1,\"state\":\"ACTIVE\","
                    "\"step_type\":\"agent_response\",\"text_delta\":\"hi\"}}\n"));
    CHECK(test, agy_line_is_quiet(
                    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":2,\"state\":\"ACTIVE\","
                    "\"step_type\":\"tool\",\"tool_name\":\"read_file\"}}\n"));
    CHECK(test, agy_line_is_quiet(
                    "{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\",\"response\":\"Done.\","
                    "\"usage\":{\"input_tokens\":50,\"output_tokens\":10}}}\n"));
}

static void t_agy_result_lines(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\","
        "\"usage\":{\"input_tokens\":99,\"output_tokens\":88,\"thinking_tokens\":77,\"cache_read_tokens\":66}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_QUIET);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 0u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_OUTPUT], 0u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_REASONING], 0u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 0u);
    line = agy_scan_line("{\"event\":\"result\",\"result\":{\"status\":\"CANCELLED\",\"error\":\"stopped\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ERROR);
    CHECK_EQ_U64(test, line.error, AGENT_ERROR_OTHER);
    line = agy_scan_line("{\"event\":\"result\",\"result\":{\"error\":\"boom\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ERROR);
    CHECK_EQ_U64(test, line.error, AGENT_ERROR_OTHER);
}

static uint8_t agy_kind_of_line(const char *text) {
    return agy_scan_line(text).kind;
}

static void t_agy_unknown_and_precedence(ctest_t *test) {
    CHECK_EQ_U64(test, agy_kind_of_line("{\"event\":\"heartbeat\"}\n"), AGENT_LINE_UNKNOWN);
    CHECK_EQ_U64(test,
                 agy_kind_of_line("{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\","
                                  "\"step_type\":\"checkpoint\"}}\n"),
                 AGENT_LINE_UNKNOWN);
    CHECK_EQ_U64(test,
                 agy_kind_of_line("{\"event\":\"step_update\",\"step_update\":{\"state\":\"PENDING\","
                                  "\"step_type\":\"tool\",\"tool_name\":\"x\"}}\n"),
                 AGENT_LINE_UNKNOWN);
    CHECK_EQ_U64(test,
                 agy_kind_of_line("{\"event\":\"step_update\",\"step_update\":{\"state\":\"ERROR\","
                                  "\"step_type\":\"agent_response\"}}\n"),
                 AGENT_LINE_UNKNOWN);
    CHECK_EQ_U64(test, agy_kind_of_line("{\"type\":\"text\",\"event\":\"init\"}\n"), AGENT_LINE_QUIET);
    CHECK_EQ_U64(test, agy_kind_of_line("{\"event\":\"init\",\"type\":\"text\"}\n"), AGENT_LINE_QUIET);
    CHECK_EQ_U64(test, agy_kind_of_line("{\"type\":\"text\",\"event\":\"other\"}\n"), AGENT_LINE_UNKNOWN);
    CHECK_EQ_U64(test, agy_kind_of_line("{\"other\":1}\n"), AGENT_LINE_UNKNOWN);
}

static void t_agy_key_order_changed(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"step_update\":{\"usage\":{\"cache_read_tokens\":12,\"input_tokens\":34},"
        "\"text_delta\":\"ok\",\"step_type\":\"agent_response\",\"state\":\"DONE\"},\"event\":\"step_update\"}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ANSWER);
    CHECK_EQ_U64(test, line.has_text, 1u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 34u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 12u);
    line = agy_scan_line(
        "{\"result\":{\"error\":\"Individual quota reached\",\"status\":\"ERROR\"},\"event\":\"result\"}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ERROR);
    CHECK_EQ_U64(test, line.error, AGENT_ERROR_QUOTA);
}

static void t_agy_cache_read_key_edges(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"usage\":{\"cache_read_tokens\":42}}}\n");
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 42u);
    line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"usage\":{\"cache_read_tokenX\":42}}}\n");
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 0u);
    line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"usage\":{\"cache_read_tokens2\":42}}}\n");
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 0u);
    line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"usage\":{\"cache_read_token\\u0073\":42}}}\n");
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 0u);
}

static void t_agy_wrong_usage_place(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"step_update\",\"usage\":{\"input_tokens\":9,\"output_tokens\":8},"
        "\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ANSWER);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 0u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_OUTPUT], 0u);
    line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\","
        "\"usage\":[{\"input_tokens\":9,\"cache_read_tokens\":7}]}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ANSWER);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 0u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 0u);
}

static void t_agy_tool_named_like_step(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"step_index\":2,\"state\":\"DONE\",\"step_type\":\"tool\","
        "\"tool_name\":\"agent_response\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TOOL);
    CHECK_EQ_STR(test, line.tool, "agent_response");
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_COMPLETED);
}

static void t_agy_embedded_output_ignored(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"step_update\",\"step_update\":{\"step_index\":2,\"state\":\"DONE\",\"step_type\":\"tool\","
        "\"tool_name\":\"read_file\",\"tool_info\":{\"name\":\"read_file\","
        "\"output\":\"{\\\"event\\\":\\\"result\\\",\\\"result\\\":{\\\"status\\\":\\\"ERROR\\\","
        "\\\"error\\\":\\\"quota\\\"}}\"}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TOOL);
    CHECK_EQ_STR(test, line.tool, "read_file");
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_COMPLETED);
    CHECK_EQ_U64(test, line.error, AGENT_ERROR_NONE);
}

static void t_agy_error_messages(ctest_t *test) {
    agent_line line = agy_scan_line(
        "{\"event\":\"result\",\"result\":{\"status\":\"ERROR\","
        "\"error\":\"Individual quota reached. Please upgrade. Resets in 1h2m3s.\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ERROR);
    CHECK_EQ_U64(test, line.error, AGENT_ERROR_QUOTA);
    line = agy_scan_line(
        "{\"event\":\"result\",\"result\":{\"status\":\"ERROR\","
        "\"error\":\"authentication failed or timed out\"}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_ERROR);
    CHECK_EQ_U64(test, line.error, AGENT_ERROR_AUTH);
}

static void t_agy_layout_and_scan_ok(ctest_t *test) {
    static const char partial[] = "{\"event\":\"step_update\",\"step_update\":{\"usage\":{\"cache_read_tok";
    agent_input input = {.bytes = (const unsigned char *)partial, .len = sizeof partial - 1u, .chunk = 0u, .offset = 0u};
    agent_line line;
    CHECK_EQ_U64(test, sizeof(agent_scan), 224u);
    CHECK_EQ_U64(test, sizeof(agent_line), 104u);
    CHECK_EQ_U64(test, offsetof(agent_scan, lex), 82u);
    CHECK_EQ_U64(test, offsetof(agent_scan, event), 98u);
    CHECK_EQ_U64(test, offsetof(agent_scan, key), 104u);
    CHECK_EQ_U64(test, offsetof(agent_scan, capture), 120u);
    CHECK_EQ_U64(test, offsetof(agent_scan, tool), 184u);
    agent_begin(&agy_scan);
    (void)agent_feed(&agy_scan, &input, &line);
    CHECK(test, agent_scan_ok(&agy_scan));
    agy_scan.event = 200u;
    CHECK(test, !agent_scan_ok(&agy_scan));
    agent_begin(&agy_scan);
    agy_scan.step_type = 200u;
    CHECK(test, !agent_scan_ok(&agy_scan));
    agent_begin(&agy_scan);
    agy_scan.has_text = 2u;
    CHECK(test, !agent_scan_ok(&agy_scan));
}

CTEST_SUITE("agent_agy",
            {"answer_reads_tokens_and_text", t_agy_answer_reads_tokens_and_text},
            {"answer_text_and_cost", t_agy_answer_text_and_cost},
            {"tool_and_state", t_agy_tool_and_state},
            {"quiet_lines", t_agy_quiet_lines},
            {"result_lines", t_agy_result_lines},
            {"unknown_and_precedence", t_agy_unknown_and_precedence},
            {"key_order_changed", t_agy_key_order_changed},
            {"cache_read_key_edges", t_agy_cache_read_key_edges},
            {"wrong_usage_place", t_agy_wrong_usage_place},
            {"tool_named_like_step", t_agy_tool_named_like_step},
            {"embedded_output_ignored", t_agy_embedded_output_ignored},
            {"error_messages", t_agy_error_messages},
            {"layout_and_scan_ok", t_agy_layout_and_scan_ok})
