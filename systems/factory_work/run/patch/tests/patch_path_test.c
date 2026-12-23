#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"

enum { TEST_BAD_COUNT = 8, TEST_ALLOW_COUNT = 4 };

static void t_denied_paths_and_allowed_paths(ctest_t *test) {
    static const char *const denied[TEST_BAD_COUNT] = {
        ".GitHub/a", "a/.git/config", "gate", "gate/x", "docs/AGENTS.md",
        ".gitmodules", "a/AGENTS.MD", ".Claude/x"};
    static const char *const allowed[TEST_ALLOW_COUNT] = {"gateway/x", ".gitignore", "docs/agents.txt", "a/gate"};
    for (size_t index = 0; index < TEST_BAD_COUNT; index++) {
        CHECK(test, patch_path_ok(denied[index], strlen(denied[index])));
        CHECK(test, patch_path_denied(denied[index], strlen(denied[index])));
    }
    for (size_t index = 0; index < TEST_ALLOW_COUNT; index++) {
        CHECK(test, patch_path_ok(allowed[index], strlen(allowed[index])));
        CHECK(test, !patch_path_denied(allowed[index], strlen(allowed[index])));
    }
    CHECK(test, !patch_path_denied(NULL, 1));
    CHECK(test, !patch_path_denied("", 0));
}

static void t_agent_files_are_denied_in_any_directory(ctest_t *test) {
    static const char *const denied[] = {
        "apps/.claude/settings.json", "apps/.agents/skills/a.md", "apps/.opencode/agent/a.md", ".agent/rules/a.md",
        ".gemini/settings.json", ".cursor/rules/a.mdc", ".codex/config.toml", "CLAUDE.local.md", "docs/GEMINI.md",
        "AGENTS.override.md", ".mcp.json", ".cursorrules", "AGENTS.md/a.txt", "docs/Opencode.JSON/a.txt"};
    static const char *const allowed[] = {"docs/claude.txt", "apps/agents/a.c", "lib/cursor/cursor.c",
                                          "apps/.github/a"};
    for (size_t index = 0; index < sizeof denied / sizeof denied[0]; index++) {
        CHECK(test, patch_path_ok(denied[index], strlen(denied[index])));
        CHECK(test, patch_path_denied(denied[index], strlen(denied[index])));
    }
    for (size_t index = 0; index < sizeof allowed / sizeof allowed[0]; index++) {
        CHECK(test, !patch_path_denied(allowed[index], strlen(allowed[index])));
    }
}

static void t_every_agent_name_is_denied_as_file_and_as_folder(ctest_t *test) {
    char path[PATCH_PATH_MAX];
    for (size_t index = 0; index < PATCH_AGENT_NAMES; index++) {
        size_t len = strlen(patch_agent_names[index]);
        CHECK(test, len > 0u && len + sizeof "docs/" + 2u < sizeof path);
        memcpy(path, "docs/", 5u);
        memcpy(path + 5u, patch_agent_names[index], len);
        memcpy(path + 5u + len, "/x", 2u);
        CHECK(test, patch_path_denied(patch_agent_names[index], len));
        CHECK(test, patch_path_denied(path, len + 5u) && patch_path_denied(path, len + 7u));
    }
}

static void t_tool_settings_are_denied_in_any_directory(ctest_t *test) {
    static const char *const denied[] = {
        ".gitattributes", "docs/.gitattributes", "docs/.GitAttributes", ".lfsconfig", "a/.LFSConfig",
        ".buckconfig", "lib/base/.buckconfig", ".BuckConfig", ".buckconfig.local", ".buckconfig.d/extra"};
    static const char *const allowed[] = {"docs/gitattributes", ".gitattributes.md", "lfsconfig", "tools/buckconfig.c",
                                          ".gitignore"};
    for (size_t index = 0; index < sizeof denied / sizeof denied[0]; index++) {
        CHECK(test, patch_path_ok(denied[index], strlen(denied[index])));
        CHECK(test, patch_path_denied(denied[index], strlen(denied[index])));
    }
    for (size_t index = 0; index < sizeof allowed / sizeof allowed[0]; index++) {
        CHECK(test, !patch_path_denied(allowed[index], strlen(allowed[index])));
    }
}

static void t_odd_paths_are_rejected(ctest_t *test) {
    static const char *const bad[] = {"/a", "a//b", "a/../b", "./a", "a b", "\"a\303\""};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !patch_path_ok(bad[index], strlen(bad[index])));
    }
    CHECK(test, !patch_path_ok(NULL, 1));
    CHECK(test, !patch_path_ok("", 0));
}

static void t_path_length_bounds_and_alphabet(ctest_t *test) {
    char path[PATCH_PATH_MAX + 1];
    for (size_t offset = 0; offset < sizeof path; offset++) {
        path[offset] = 'a';
    }
    CHECK(test, patch_path_ok(path, PATCH_PATH_MAX));
    CHECK(test, !patch_path_ok(path, PATCH_PATH_MAX + 1u));
    CHECK(test, patch_path_ok("A-z_0.9/plus+at@", strlen("A-z_0.9/plus+at@")));
    CHECK(test, patch_path_ok("..a/.b/...", strlen("..a/.b/...")));
    CHECK(test, !patch_path_ok("a/", 2));
    CHECK(test, !patch_path_ok("a/.", 3));
    CHECK(test, !patch_path_ok("a/..", 4));
}

CTEST_SUITE("patch_path",
            {"denied_paths_and_allowed_paths", t_denied_paths_and_allowed_paths},
            {"agent_files_are_denied_in_any_directory", t_agent_files_are_denied_in_any_directory},
            {"every_agent_name_is_denied_as_file_and_as_folder", t_every_agent_name_is_denied_as_file_and_as_folder},
            {"tool_settings_are_denied_in_any_directory", t_tool_settings_are_denied_in_any_directory},
            {"odd_paths_are_rejected", t_odd_paths_are_rejected},
            {"path_length_bounds_and_alphabet", t_path_length_bounds_and_alphabet})
