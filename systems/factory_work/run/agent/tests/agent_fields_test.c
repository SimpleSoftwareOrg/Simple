#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/agent/agent.h"

static agent_scan scan;

static agent_line one_line(const char *text) {
    agent_input input = {.bytes = (const unsigned char *)text, .len = strlen(text), .chunk = 0u, .offset = 0u};
    agent_line line;
    agent_begin(&scan);
    (void)agent_feed(&scan, &input, &line);
    return line;
}

static uint64_t cost_of(const char *number) {
    static char text[128];
    snprintf(text, sizeof text, "{\"type\":\"step_finish\",\"part\":{\"cost\":%s}}\n", number);
    return one_line(text).cost_micro;
}

static uint64_t input_of(const char *number) {
    static char text[128];
    snprintf(text, sizeof text, "{\"type\":\"step_finish\",\"part\":{\"tokens\":{\"input\":%s}}}\n", number);
    return one_line(text).tokens[AGENT_TOKEN_INPUT];
}

static uint8_t error_of(const char *inner) {
    static char text[256];
    agent_line line;
    snprintf(text, sizeof text, "{\"type\":\"error\",\"timestamp\":1,\"error\":%s}\n", inner);
    line = one_line(text);
    return line.kind == AGENT_LINE_ERROR ? line.error : UINT8_MAX;
}

static void t_usage_tokens_and_cost_are_read(ctest_t *test) {
    agent_line line = one_line("{\"type\":\"step_finish\",\"part\":{\"cost\":0.0123,\"tokens\":{\"input\":4445,\"output\":2073,"
                               "\"reasoning\":105,\"cache\":{\"read\":4864,\"write\":7}}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_USAGE);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 4445u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_OUTPUT], 2073u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_REASONING], 105u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_READ], 4864u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_CACHE_WRITE], 7u);
    CHECK_EQ_U64(test, line.cost_micro, 12300u);
    CHECK_EQ_U64(test, line.has_cost, 1u);
    line = one_line("{\"type\":\"step_finish\",\"part\":{\"tokens\":{\"input\":1}}}\n");
    CHECK_EQ_U64(test, line.has_cost, 0u);
    CHECK_EQ_U64(test, line.cost_micro, 0u);
}

static void t_numbers_scale_and_saturate(ctest_t *test) {
    CHECK_EQ_U64(test, cost_of("1.5e-3"), 1500u);
    CHECK_EQ_U64(test, cost_of("2E2"), 200000000u);
    CHECK_EQ_U64(test, cost_of("-1"), 0u);
    CHECK_EQ_U64(test, cost_of("0.0000001"), 0u);
    CHECK_EQ_U64(test, input_of("1e3"), 1000u);
    CHECK_EQ_U64(test, input_of("12.9"), 12u);
    CHECK_EQ_U64(test, input_of("1e-2"), 0u);
    CHECK_EQ_U64(test, input_of("1E+2"), 100u);
    CHECK_EQ_U64(test, input_of("99999999999999999999"), UINT64_MAX);
    CHECK_EQ_U64(test, input_of("18446744073709551615"), 18446744073709551600u);
    CHECK_EQ_U64(test, input_of("1e999"), UINT64_MAX);
    CHECK_EQ_U64(test, input_of("0e999"), 0u);
    CHECK_EQ_U64(test, input_of("\"12\""), 0u);
}

static void t_the_tool_name_and_state_are_kept(ctest_t *test) {
    agent_line line = one_line("{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"status\":\"completed\","
                               "\"input\":{\"tool\":\"x\"}}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TOOL);
    CHECK_EQ_STR(test, line.tool, "shell");
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_COMPLETED);
    line = one_line("{\"type\":\"tool_use\",\"part\":{\"state\":{\"status\":\"error\"},\"tool\":\"read\"}}\n");
    CHECK_EQ_STR(test, line.tool, "read");
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_ERROR);
    line = one_line("{\"type\":\"tool_use\",\"part\":{\"tool\":\"glob\",\"state\":{\"status\":\"running\"}}}\n");
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_OTHER);
    line = one_line("{\"type\":\"tool_use\",\"part\":{\"tool\":\"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwx\"}}\n");
    CHECK_EQ_MEM(test, line.tool, AGENT_TOOL_BYTES, "abcdefghijklmnopqrstuvwxyzabcdefghijklmn", AGENT_TOOL_BYTES);
    CHECK_EQ_U64(test, line.tool_state, AGENT_TOOL_NONE);
}

static void t_targets_need_their_exact_path(ctest_t *test) {
    agent_line line = one_line("{\"part\":{\"tool\":\"x\"},\"type\":\"tool_use\"}\n");
    CHECK_EQ_STR(test, line.tool, "x");
    line = one_line("{\"type\":\"tool_use\",\"tool\":\"y\",\"part\":[{\"tool\":\"z\"}]}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TOOL);
    CHECK_EQ_U64(test, (uint8_t)line.tool[0], 0u);
    line = one_line("{\"type\":\"step_finish\",\"tokens\":{\"input\":5}}\n");
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 0u);
    line = one_line("{\"type\":\"step_finish\",\"part\":{\"tokens\":[{\"input\":5}]}}\n");
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 0u);
    line = one_line("{\"type\":\"step_finish\",\"part\":{\"cost\":\"0.5\"}}\n");
    CHECK_EQ_U64(test, line.has_cost, 0u);
    line = one_line("{\"type\":\"text\",\"part\":{\"tool\":\"shell\",\"tokens\":{\"input\":9}}}\n");
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TEXT);
    CHECK_EQ_U64(test, (uint8_t)line.tool[0], 0u);
    CHECK_EQ_U64(test, line.tokens[AGENT_TOKEN_INPUT], 0u);
}

static void t_error_kinds_follow_the_runner_rules(ctest_t *test) {
    CHECK_EQ_U64(test, error_of("{\"type\":\"provider.auth\",\"message\":\"Invalid credential\"}"), AGENT_ERROR_AUTH);
    CHECK_EQ_U64(test, error_of("{\"name\":\"AuthError\",\"data\":{\"message\":\"x\"}}"), AGENT_ERROR_AUTH);
    CHECK_EQ_U64(test, error_of("{\"type\":\"unknown\",\"message\":\"HTTP 401 UNAUTHORIZED\"}"), AGENT_ERROR_AUTH);
    CHECK_EQ_U64(test, error_of("{\"type\":\"provider.error\",\"message\":\"individual quota reached. please upgrade your "
                                "subscription\"}"),
                 AGENT_ERROR_QUOTA);
    CHECK_EQ_U64(test, error_of("{\"type\":\"provider.internal\",\"message\":\"server_error: Network connection lost.\"}"),
                 AGENT_ERROR_PROVIDER);
    CHECK_EQ_U64(test, error_of("{\"type\":\"unknown\",\"message\":\"Transport: ECONNRESET\"}"), AGENT_ERROR_OTHER);
    CHECK_EQ_U64(test, error_of("{\"name\":\"provider.no-route\",\"data\":{\"message\":\"Model unavailable\"}}"), AGENT_ERROR_OTHER);
}

static void t_a_status_decides_first(ctest_t *test) {
    agent_line line;
    CHECK_EQ_U64(test, error_of("{\"status\":429.0,\"message\":\"slow down\"}"), AGENT_ERROR_QUOTA);
    CHECK_EQ_U64(test, error_of("{\"statusCode\":403}"), AGENT_ERROR_AUTH);
    CHECK_EQ_U64(test, error_of("{\"data\":{\"statusCode\":401}}"), AGENT_ERROR_AUTH);
    CHECK_EQ_U64(test, error_of("{\"status\":503,\"type\":\"provider.auth\"}"), AGENT_ERROR_PROVIDER);
    CHECK_EQ_U64(test, error_of("{\"status\":404,\"message\":\"quota\"}"), AGENT_ERROR_QUOTA);
    CHECK_EQ_U64(test, error_of("{\"message\":\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx quota\"}"),
                 AGENT_ERROR_OTHER);
    CHECK_EQ_U64(test, error_of("{}"), AGENT_ERROR_OTHER);
    line = one_line("{\"type\":\"text\",\"error\":{\"type\":\"provider.auth\"}}\n");
    CHECK_EQ_U64(test, line.error, AGENT_ERROR_NONE);
}

static void t_a_used_up_allowance_is_a_quota(ctest_t *test) {
    CHECK_EQ_U64(test, error_of("{\"type\":\"provider.quota\",\"message\":\"anything\"}"), AGENT_ERROR_QUOTA);
    CHECK_EQ_U64(test, error_of("{\"type\":\"unknown\",\"message\":\"PlanLimitError: usage limit reached (weekly)\"}"),
                 AGENT_ERROR_QUOTA);
    CHECK_EQ_U64(test, error_of("{\"type\":\"provider.quota\",\"status\":401}"), AGENT_ERROR_AUTH);
    CHECK_EQ_U64(test, error_of("{\"type\":\"provider.quota\",\"message\":\"unauthorized\"}"), AGENT_ERROR_AUTH);
    CHECK_EQ_U64(test, error_of("{\"type\":\"provider.quotas\",\"message\":\"x\"}"), AGENT_ERROR_OTHER);
}

CTEST_SUITE("agent_fields",
            {"usage_tokens_and_cost_are_read", t_usage_tokens_and_cost_are_read},
            {"numbers_scale_and_saturate", t_numbers_scale_and_saturate},
            {"the_tool_name_and_state_are_kept", t_the_tool_name_and_state_are_kept},
            {"targets_need_their_exact_path", t_targets_need_their_exact_path},
            {"error_kinds_follow_the_runner_rules", t_error_kinds_follow_the_runner_rules},
            {"a_status_decides_first", t_a_status_decides_first},
            {"a_used_up_allowance_is_a_quota", t_a_used_up_allowance_is_a_quota})
