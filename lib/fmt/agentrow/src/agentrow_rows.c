#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/agentrow/agentrow.h"

static const char *const agentrow_nothing[] = {NULL};

static const char *const agentrow_claude_start[] = {
    "-p",      "{prompt}", "--verbose",  "--output-format", "stream-json", "--permission-mode", "dontAsk",
    "--model", "{model}",  "--settings", "{settings}",      NULL,
};

static const char *const agentrow_claude_go_on[] = {
    "-p",      "{prompt}", "--verbose",  "--output-format", "stream-json", "--permission-mode", "dontAsk",
    "--model", "{model}",  "--settings", "{settings}",      "--resume",    "{session}",         NULL,
};

static const char *const agentrow_antigravity_start[] = {
    "-p",         "{prompt}",   "--output-format", "stream-json", "--no-server", "--dangerously-skip-permissions",
    "--settings", "{settings}", "--model",         "{model}",     NULL,
};

static const char *const agentrow_antigravity_go_on[] = {
    "-p",         "{prompt}",   "--output-format", "stream-json", "--no-server",    "--dangerously-skip-permissions",
    "--settings", "{settings}", "--model",         "{model}",     "--conversation", "{session}",
    NULL,
};

static const char *const agentrow_opencode_start[] = {
    "run", "--standalone", "--auto", "--format", "json", "-m", "{model}", "{prompt}", NULL,
};

static const char *const agentrow_opencode_go_on[] = {
    "run", "--standalone", "--auto", "--format", "json", "-m", "{model}", "-s", "{session}", "{prompt}", NULL,
};

static const char *const agentrow_opencode_environment[] = {"OPENCODE_CONFIG={settings}", NULL};

static const agentrow_mark agentrow_claude_marks[] = {
    {.sign = AGENTROW_DONE, .when = {{"type", "result", AGENTROW_IS}, {"subtype", "success", AGENTROW_IS}, {"is_error", "false", AGENTROW_IS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"type", "assistant", AGENTROW_IS}, {"error", "authentication_failed", AGENTROW_IS}}},
    {.sign = AGENTROW_LIMIT,
     .when = {{"type", "rate_limit_event", AGENTROW_IS}, {"rate_limit_info.status", "rejected", AGENTROW_IS}},
     .take = "rate_limit_info.resetsAt"},
    {.sign = AGENTROW_FAILED, .when = {{"type", "result", AGENTROW_IS}}},
};

static const agentrow_mark agentrow_antigravity_marks[] = {
    {.sign = AGENTROW_DONE, .when = {{"event", "result", AGENTROW_IS}, {"result.status", "SUCCESS", AGENTROW_IS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"event", "result", AGENTROW_IS}, {"result.error", "invalid credential", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"event", "result", AGENTROW_IS}, {"result.error", "unauthorized", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"event", "result", AGENTROW_IS}, {"result.error", "authentication_error", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"event", "result", AGENTROW_IS}, {"result.error", "authentication failed", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LIMIT, .when = {{"event", "result", AGENTROW_IS}, {"result.error", "quota", AGENTROW_HOLDS}}, .take = "result.error"},
    {.sign = AGENTROW_FAILED, .when = {{"event", "result", AGENTROW_IS}}},
};

static const agentrow_mark agentrow_opencode_marks[] = {
    {.sign = AGENTROW_ANSWER, .when = {{"type", "text", AGENTROW_IS}}},
    {.sign = AGENTROW_WORK, .when = {{"type", "tool_use", AGENTROW_IS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"type", "error", AGENTROW_IS}, {"error.type", "provider.auth", AGENTROW_IS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"type", "error", AGENTROW_IS}, {"error.message", "invalid credential", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"type", "error", AGENTROW_IS}, {"error.message", "unauthorized", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"type", "error", AGENTROW_IS}, {"error.message", "authentication_error", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LOGIN, .when = {{"type", "error", AGENTROW_IS}, {"error.message", "authentication failed", AGENTROW_HOLDS}}},
    {.sign = AGENTROW_LIMIT, .when = {{"type", "error", AGENTROW_IS}, {"error.type", "provider.quota", AGENTROW_IS}}, .take = "error.message"},
    {.sign = AGENTROW_LIMIT, .when = {{"type", "error", AGENTROW_IS}, {"error.message", "usage limit", AGENTROW_HOLDS}}, .take = "error.message"},
    {.sign = AGENTROW_LIMIT, .when = {{"type", "error", AGENTROW_IS}, {"error.message", "quota", AGENTROW_HOLDS}}, .take = "error.message"},
    {.sign = AGENTROW_FAILED, .when = {{"type", "error", AGENTROW_IS}}},
};

static const agentrow agentrow_rows[] = {
    {
        .name = "Claude Code",
        .program = "claude",
        .start = agentrow_claude_start,
        .go_on = agentrow_claude_go_on,
        .environment = agentrow_nothing,
        .session = "session_id",
        .marks = agentrow_claude_marks,
        .mark_count = sizeof agentrow_claude_marks / sizeof agentrow_claude_marks[0],
    },
    {
        .name = "Antigravity",
        .program = "agy",
        .start = agentrow_antigravity_start,
        .go_on = agentrow_antigravity_go_on,
        .environment = agentrow_nothing,
        .session = "conversation_id",
        .marks = agentrow_antigravity_marks,
        .mark_count = sizeof agentrow_antigravity_marks / sizeof agentrow_antigravity_marks[0],
    },
    {
        .name = "OpenCode",
        .program = "opencode",
        .start = agentrow_opencode_start,
        .go_on = agentrow_opencode_go_on,
        .environment = agentrow_opencode_environment,
        .session = "sessionID",
        .marks = agentrow_opencode_marks,
        .mark_count = sizeof agentrow_opencode_marks / sizeof agentrow_opencode_marks[0],
    },
};

const agentrow *agentrow_at(uint32_t place) {
    return place < sizeof agentrow_rows / sizeof agentrow_rows[0] ? &agentrow_rows[place] : NULL;
}
