#include "lib/fmt/agentrow/tests/agentrow_samples.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CLAUDE_INIT "{\"type\":\"system\",\"subtype\":\"init\",\"session_id\":\"s-1\",\"tools\":[\"Read\"]}\n"
#define CLAUDE_RESULT(subtype, rest) "{\"type\":\"result\",\"subtype\":\"" subtype "\"," rest ",\"session_id\":\"s-1\"}\n"
#define CLAUDE_LIMIT(status) \
    "{\"type\":\"rate_limit_event\",\"rate_limit_info\":{\"status\":\"" status "\",\"resetsAt\":1790000000},\"session_id\":\"s-1\"}\n"

#define ANTIGRAVITY_INIT "{\"event\":\"init\",\"conversation_id\":\"c-1\",\"init\":{\"model\":\"m\"}}\n"
#define ANTIGRAVITY_STEP "{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"read_file\"}}\n"
#define ANTIGRAVITY_ERROR(error) "{\"event\":\"result\",\"result\":{\"status\":\"ERROR\",\"response\":\"\",\"error\":\"" error "\"}}\n"

#define OPENCODE_START "{\"type\":\"step_start\",\"sessionID\":\"ses_1\",\"part\":{\"type\":\"step-start\"}}\n"
#define OPENCODE_TOOL "{\"type\":\"tool_use\",\"sessionID\":\"ses_1\",\"part\":{\"tool\":\"shell\",\"state\":{\"status\":\"completed\"}}}\n"
#define OPENCODE_TEXT "{\"type\":\"text\",\"sessionID\":\"ses_1\",\"part\":{\"text\":\"Done.\"}}\n"
#define OPENCODE_ERROR(type, message) \
    "{\"type\":\"error\",\"sessionID\":\"ses_1\",\"error\":{\"type\":\"" type "\",\"message\":\"" message "\"}}\n"

const agentrow_sample agentrow_samples[AGENTROW_SAMPLES] = {
    {AGENTROW_CLAUDE,
     CLAUDE_INIT "{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"tool_use\",\"name\":\"Read\"}]},\"session_id\":\"s-1\"}\n",
     "none[s-1]\nnone[s-1]\n"},
    {AGENTROW_CLAUDE, CLAUDE_INIT CLAUDE_RESULT("success", "\"is_error\":false,\"result\":\"Done.\""), "none[s-1]\ndone[s-1]\n"},
    {AGENTROW_CLAUDE, CLAUDE_LIMIT("allowed_warning") CLAUDE_LIMIT("rejected") CLAUDE_RESULT("success", "\"is_error\":true"),
     "none[s-1]\nlimit[s-1]1790000000\nfailed[s-1]\n"},
    {AGENTROW_CLAUDE,
     CLAUDE_INIT
     "{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"text\",\"text\":\"Please log in\"}]},\"session_id\":\"s-1\","
     "\"error\":\"authentication_failed\"}\n" CLAUDE_RESULT(
         "success", "\"is_error\":true,\"api_error_status\":null,\"result\":\"Please log in\",\"terminal_reason\":\"api_error\""),
     "none[s-1]\nlogin[s-1]\nfailed[s-1]\n"},
    {AGENTROW_CLAUDE, CLAUDE_RESULT("error_during_execution", "\"is_error\":true") CLAUDE_RESULT("error_max_turns", "\"is_error\":false"),
     "failed[s-1]\nfailed[s-1]\n"},
    {AGENTROW_ANTIGRAVITY, ANTIGRAVITY_INIT ANTIGRAVITY_STEP, "none[c-1]\nnone[]\n"},
    {AGENTROW_ANTIGRAVITY, ANTIGRAVITY_INIT "{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\",\"response\":\"Done.\"}}\n",
     "none[c-1]\ndone[]\n"},
    {AGENTROW_ANTIGRAVITY, ANTIGRAVITY_INIT ANTIGRAVITY_ERROR("Individual Quota reached. Resets in 1h2m3s."),
     "none[c-1]\nlimit[]Individual Quota reached. Resets in 1h2m3s.\n"},
    {AGENTROW_ANTIGRAVITY,
     ANTIGRAVITY_ERROR("Invalid credential") ANTIGRAVITY_ERROR("HTTP 401 Unauthorized") ANTIGRAVITY_ERROR("authentication_error: x")
         ANTIGRAVITY_ERROR("Authentication failed or timed out"),
     "login[]\nlogin[]\nlogin[]\nlogin[]\n"},
    {AGENTROW_ANTIGRAVITY, ANTIGRAVITY_ERROR("boom") "{\"event\":\"result\",\"result\":{\"status\":\"CANCELLED\"}}\n",
     "failed[]\nfailed[]\n"},
    {AGENTROW_OPENCODE, OPENCODE_START OPENCODE_TOOL, "none[ses_1]\nwork[ses_1]\n"},
    {AGENTROW_OPENCODE, OPENCODE_TOOL OPENCODE_TEXT, "work[ses_1]\nanswer[ses_1]\n"},
    {AGENTROW_OPENCODE,
     OPENCODE_ERROR("provider.quota", "Slow down, resets in 1d 2h") OPENCODE_ERROR("unknown", "Weekly Usage Limit reached")
         OPENCODE_ERROR("unknown", "No quota left"),
     "limit[ses_1]Slow down, resets in 1d 2h\nlimit[ses_1]Weekly Usage Limit reached\nlimit[ses_1]No quota left\n"},
    {AGENTROW_OPENCODE,
     OPENCODE_ERROR("provider.auth", "x") OPENCODE_ERROR("unknown", "Invalid credential") OPENCODE_ERROR("unknown", "UNAUTHORIZED")
         OPENCODE_ERROR("unknown", "authentication_error") OPENCODE_ERROR("unknown", "Authentication failed"),
     "login[ses_1]\nlogin[ses_1]\nlogin[ses_1]\nlogin[ses_1]\nlogin[ses_1]\n"},
    {AGENTROW_OPENCODE, OPENCODE_ERROR("provider.internal", "Connection lost") "{\"type\":\"error\",\"sessionID\":\"ses_1\"}\n",
     "failed[ses_1]\nfailed[ses_1]\n"},
};

static const char *const agentrow_sample_signs[] = {
    [AGENTROW_NO_SIGN] = "none", [AGENTROW_WORK] = "work",     [AGENTROW_ANSWER] = "answer", [AGENTROW_LIMIT] = "limit",
    [AGENTROW_LOGIN] = "login",  [AGENTROW_FAILED] = "failed", [AGENTROW_DONE] = "done",
};

static void agentrow_samples_line(core_buf_t *into, const agentrow_line *line) {
    core_buf_put_str(into, core_str_from_cstr(agentrow_sample_signs[line->sign]));
    core_buf_put_char(into, '[');
    core_buf_put_str(into, line->session);
    core_buf_put_char(into, ']');
    core_buf_put_str(into, line->taken);
    core_buf_put_char(into, '\n');
}

bool agentrow_samples_put(core_buf_t *into, agentrow_scan *scan, core_str_t text, size_t piece) {
    agentrow_line line;
    for (size_t used = 0; used < text.len; used += piece) {
        size_t left = text.len - used;
        core_str_t rest = {text.ptr + used, left < piece ? left : piece};
        while (agentrow_feed(scan, &rest, &line)) {
            agentrow_samples_line(into, &line);
        }
        if (rest.len != 0u) {
            return false;
        }
    }
    if (agentrow_finish(scan, &line)) {
        agentrow_samples_line(into, &line);
    }
    return !core_buf_overflow(into);
}
