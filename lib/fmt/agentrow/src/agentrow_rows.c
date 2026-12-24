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

static const agentrow agentrow_rows[] = {
    {"Claude Code", "claude", agentrow_claude_start, agentrow_claude_go_on, agentrow_nothing},
    {"Antigravity", "agy", agentrow_antigravity_start, agentrow_antigravity_go_on, agentrow_nothing},
    {"OpenCode", "opencode", agentrow_opencode_start, agentrow_opencode_go_on, agentrow_opencode_environment},
};

const agentrow *agentrow_at(uint32_t place) {
    return place < sizeof agentrow_rows / sizeof agentrow_rows[0] ? &agentrow_rows[place] : NULL;
}
