#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/shgit/tests/shgit_kit.h"

enum { WHOLE = 1 << 20 };

static shgit_kit_said g_said;

static void check_line(ctest_t *test, const char *words, uint8_t code, const char *line) {
    shgit_kit_run(words, WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK(test, !g_said.over);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, code);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK_EQ_STR(test, code == 0 ? g_said.output : g_said.errors, line);
    CHECK_EQ_STR(test, code == 0 ? g_said.errors : g_said.output, "");
}

static void t_git_add_is_not_needed(ctest_t *test) {
    static const char line[] = "git add: not needed: what you write is kept and checked by itself. To land it: ws done MESSAGE\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|add", 0, line);
    check_line(test, "git|add|.", 0, line);
}

static void t_git_commit_is_not_needed(ctest_t *test) {
    static const char line[] = "git commit: not needed: what you write is kept and checked by itself. To land it: ws done MESSAGE\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|commit", 0, line);
    check_line(test, "git|commit|-m|x", 0, line);
}

static void t_git_push_is_not_needed(ctest_t *test) {
    static const char line[] = "git push: not needed: what you write is kept and checked by itself. To land it: ws done MESSAGE\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|push", 0, line);
    check_line(test, "git|push|origin|HEAD", 0, line);
}

static void t_git_stash_puts_nothing_away(ctest_t *test) {
    static const char line[] = "git stash: nothing was put away: your changes are still in the files. To take one back: git restore PATH\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|stash", 0, line);
    check_line(test, "git|stash|pop", 0, line);
}

static void t_git_fetch_is_not_needed(ctest_t *test) {
    static const char line[] = "git fetch: not needed: your files stay at one version until you ask. To go to the latest: ws move\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|fetch", 0, line);
    check_line(test, "git|fetch|origin", 0, line);
}

static void t_git_pull_is_not_needed(ctest_t *test) {
    static const char line[] = "git pull: not needed: your files stay at one version until you ask. To go to the latest: ws move\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|pull", 0, line);
    check_line(test, "git|pull|--rebase", 0, line);
}

static void t_git_rebase_is_not_needed(ctest_t *test) {
    static const char line[] = "git rebase: not needed: your files stay at one version until you ask. To go to the latest: ws move\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|rebase", 0, line);
    check_line(test, "git|rebase|main", 0, line);
}

static void t_git_worktree_is_not_needed(ctest_t *test) {
    static const char line[] = "git worktree: not needed: this workspace is yours alone. Nothing was made or changed\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|worktree", 0, line);
    check_line(test, "git|worktree|list", 0, line);
}

static void t_git_checkout_branch_is_not_needed(ctest_t *test) {
    static const char line[] = "git checkout -b: not needed: this workspace is yours alone. Nothing was made or changed\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "git|checkout|-b", 0, line);
    check_line(test, "git|checkout|-b|new", 0, line);
}

static void t_gh_pr_has_no_requests(ctest_t *test) {
    static const char line[] = "gh pr: there are no pull requests here. To land your changes: ws done MESSAGE\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "gh|pr", 0, line);
    check_line(test, "gh|pr|create", 0, line);
}

static void t_gh_run_has_no_runs(ctest_t *test) {
    static const char line[] = "gh run: there are no runs to look at here. What the checks say: ws results\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "gh|run", 0, line);
    check_line(test, "gh|run|list", 0, line);
}

static void t_buck2_is_not_needed(ctest_t *test) {
    static const char line[] = "buck2: not needed: every edit is built and tested by itself. What came out: ws results\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "buck2", 126, line);
    check_line(test, "buck2|build|//x", 126, line);
    check_line(test, "tools/buck2|test|//x", 126, line);
}

static void t_make_is_not_needed(ctest_t *test) {
    static const char line[] = "make: not needed: every edit is built and tested by itself. What came out: ws results\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "make", 126, line);
    check_line(test, "make|all", 126, line);
}

static void t_docker_is_not_reached(ctest_t *test) {
    static const char line[] = "docker: other machines and the network are not reached from here. Say in your answer what you need from there\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "docker", 126, line);
    check_line(test, "docker|ps", 126, line);
}

static void t_ssh_is_not_reached(ctest_t *test) {
    static const char line[] = "ssh: other machines and the network are not reached from here. Say in your answer what you need from there\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "ssh", 126, line);
    check_line(test, "ssh|host", 126, line);
}

static void t_curl_is_not_reached(ctest_t *test) {
    static const char line[] = "curl: other machines and the network are not reached from here. Say in your answer what you need from there\n";
    CHECK(test, shgit_kit_open());
    check_line(test, "curl", 126, line);
    check_line(test, "curl|-s|x", 126, line);
}

static void t_a_push_is_not_an_error(ctest_t *test) {
    CHECK(test, shgit_kit_open());
    shgit_kit_run("git|push|origin|HEAD", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
}

static void t_history_is_for_the_box(ctest_t *test) {
    static const char *const cases[] = {
        "git|log",      "git|show|HEAD", "git|blame|a", "git|grep|x", "git|reset",       "git|switch|x",
        "git|-c|a=b|status", "git",      "gh",          "gh|issue|view|1", "git|status|-b",
    };
    CHECK(test, shgit_kit_open());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        shgit_kit_run(cases[index], WHOLE, SHGIT_KIT_ROOM, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    }
}

static void t_knows(ctest_t *test) {
    static const char *const known[] = {"git", "gh", "buck2", "make", "docker", "ssh", "curl", "tools/buck2"};
    static const char *const unknown[] = {"gitk", "tools/make", "buck2x", ""};
    for (size_t index = 0; index < sizeof known / sizeof known[0]; index++) {
        CHECK(test, shgit_knows(core_str_from_cstr(known[index])));
    }
    for (size_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        CHECK(test, !shgit_knows(core_str_from_cstr(unknown[index])));
    }
}

CTEST_SUITE("shgit_words", {"git_add_is_not_needed", t_git_add_is_not_needed}, {"git_commit_is_not_needed", t_git_commit_is_not_needed},
            {"git_push_is_not_needed", t_git_push_is_not_needed}, {"git_stash_puts_nothing_away", t_git_stash_puts_nothing_away},
            {"git_fetch_is_not_needed", t_git_fetch_is_not_needed}, {"git_pull_is_not_needed", t_git_pull_is_not_needed},
            {"git_rebase_is_not_needed", t_git_rebase_is_not_needed}, {"git_worktree_is_not_needed", t_git_worktree_is_not_needed},
            {"git_checkout_branch_is_not_needed", t_git_checkout_branch_is_not_needed}, {"gh_pr_has_no_requests", t_gh_pr_has_no_requests},
            {"gh_run_has_no_runs", t_gh_run_has_no_runs}, {"buck2_is_not_needed", t_buck2_is_not_needed},
            {"make_is_not_needed", t_make_is_not_needed}, {"docker_is_not_reached", t_docker_is_not_reached},
            {"ssh_is_not_reached", t_ssh_is_not_reached}, {"curl_is_not_reached", t_curl_is_not_reached},
            {"a_push_is_not_an_error", t_a_push_is_not_an_error}, {"history_is_for_the_box", t_history_is_for_the_box}, {"knows", t_knows})
