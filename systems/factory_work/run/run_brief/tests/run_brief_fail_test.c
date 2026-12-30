#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/agents.h"
#include "systems/factory_work/run/brief/issue_42.h"
#include "systems/factory_work/run/run_brief/tests/brief_bench.h"

enum { RUN = 1000, OTHER = 2000, THIRD = 3000, LONG_RULES = 16385, OLD_TAKES_NO_SLOT = 3 };

static const char base_line[] = "0123456789abcdef0123456789abcdef01234567\n";
static char long_rules[LONG_RULES];

static bool card_and_head(uint64_t run_id, const void *card, size_t len) {
    uint64_t issue = brief_step_id(run_id, BRIEF_STEP_ISSUE);
    uint64_t head = brief_step_id(run_id, BRIEF_STEP_HEAD);
    if (brief_bench_output(issue, card, len) != EVTEST_OK || brief_bench_exit(issue, 0, 1u) != EVTEST_OK) return false;
    if (brief_bench_output(head, base_line, sizeof base_line - 1u) != EVTEST_OK) return false;
    return brief_bench_exit(head, 0, 1u) == EVTEST_OK;
}

static bool rules_of(uint64_t run_id, const void *rules, size_t len) {
    uint64_t step_id = brief_step_id(run_id, BRIEF_STEP_RULES);
    if (brief_bench_output(step_id, rules, len) != EVTEST_OK) return false;
    return brief_bench_exit(step_id, 0, 1u) == EVTEST_OK;
}

static bool failed_with(uint64_t run_id, uint8_t step, uint8_t reason) {
    run_brief_failed failed = {.run_id = run_id, .task_id = BRIEF_BENCH_TASK, .step = step, .reason = reason};
    return brief_bench_has(RUN_BRIEF_FAILED, &failed, sizeof failed);
}

static void t_bad_and_duplicate_wants_are_refused(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(0u, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, failed_with(0u, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_BAD));
    CHECK_EQ_I64(test, brief_bench_want(72057594037927936u, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, failed_with(72057594037927936u, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_BAD));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, failed_with(RUN, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_TAKEN));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, brief_bench_table()->refused, 3u);
    CHECK(test, brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->state == RUN_BRIEF_SLOT_WORKING);
}

static void t_a_failed_step_ends_the_brief(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_ISSUE), 128, 0u), EVTEST_OK);
    CHECK(test, failed_with(RUN, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_EXIT));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, brief_bench_want(OTHER, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_output(brief_step_id(OTHER, BRIEF_STEP_ISSUE), brief_issue_42, brief_issue_42_len),
                 EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(OTHER, BRIEF_STEP_ISSUE), 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_end(RUN_PROC_KILLED, brief_step_id(OTHER, BRIEF_STEP_HEAD)), EVTEST_OK);
    CHECK(test, failed_with(OTHER, BRIEF_STEP_HEAD, RUN_BRIEF_WHY_ENDED));
    CHECK_EQ_I64(test, brief_bench_want(THIRD, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_end(RUN_PROC_START_REFUSED, brief_step_id(THIRD, BRIEF_STEP_ISSUE)), EVTEST_OK);
    CHECK(test, failed_with(THIRD, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_REFUSED));
    CHECK_EQ_I64(test, brief_bench_end(RUN_PROC_TIMED_OUT, brief_step_id(RUN, BRIEF_STEP_ISSUE)), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_BRIEF_FAILED), 0u);
    CHECK(test, brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->why == RUN_BRIEF_WHY_EXIT);
}

static void t_missing_output_fails_the_step(ctest_t *test) {
    uint64_t head = brief_step_id(THIRD, BRIEF_STEP_HEAD);
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_ISSUE), 0, 1u), EVTEST_OK);
    CHECK(test, failed_with(RUN, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_OUTPUT));
    CHECK_EQ_I64(test, brief_bench_want(OTHER, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_output(brief_step_id(OTHER, BRIEF_STEP_ISSUE), brief_issue_42, brief_issue_42_len),
                 EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(OTHER, BRIEF_STEP_ISSUE), 0, 2u), EVTEST_OK);
    CHECK(test, failed_with(OTHER, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_OUTPUT));
    CHECK_EQ_I64(test, brief_bench_want(THIRD, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_output(brief_step_id(THIRD, BRIEF_STEP_ISSUE), brief_issue_42, brief_issue_42_len),
                 EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(THIRD, BRIEF_STEP_ISSUE), 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_output(head, "not a hash\n", 11u), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_BRIEF_BASED), 0u);
    CHECK_EQ_I64(test, brief_bench_exit(head, 0, 1u), EVTEST_OK);
    CHECK(test, failed_with(THIRD, BRIEF_STEP_HEAD, RUN_BRIEF_WHY_OUTPUT));
}

static void t_a_bad_card_fails_the_compose(ctest_t *test) {
    static const char no_list[] = "{\"title\":\"t\",\"author_association\":\"MEMBER\",\"pull_request\":false,"
                                  "\"body\":\"No list here.\"}";
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(RUN, "not json", 8u));
    CHECK(test, rules_of(RUN, brief_agents, brief_agents_len));
    CHECK(test, failed_with(RUN, BRIEF_STEP_STORE, RUN_BRIEF_WHY_ISSUE));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_IO_BLOB_PART), 0u);
    CHECK_EQ_I64(test, brief_bench_want(OTHER, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(OTHER, no_list, sizeof no_list - 1u));
    CHECK(test, rules_of(OTHER, brief_agents, brief_agents_len));
    CHECK(test, failed_with(OTHER, BRIEF_STEP_STORE, RUN_BRIEF_WHY_NO_DONE));
}

static void t_long_rules_fail_the_compose(ctest_t *test) {
    memset(long_rules, 'r', sizeof long_rules);
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(THIRD, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(THIRD, brief_issue_42, brief_issue_42_len));
    CHECK(test, rules_of(THIRD, long_rules, sizeof long_rules));
    CHECK(test, failed_with(THIRD, BRIEF_STEP_STORE, RUN_BRIEF_WHY_RULES));
    CHECK(test, brief_bench_slot(THIRD) != NULL && brief_bench_slot(THIRD)->state == RUN_BRIEF_SLOT_FAILED);
}

static void t_a_commit_without_the_files_of_the_project_says_so(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(RUN, brief_issue_42, brief_issue_42_len));
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_RULES), 128, 0u), EVTEST_OK);
    CHECK(test, failed_with(RUN, BRIEF_STEP_RULES, RUN_BRIEF_WHY_RULES));
    CHECK_EQ_I64(test, brief_bench_want(OTHER, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(OTHER, brief_issue_42, brief_issue_42_len));
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(OTHER, BRIEF_STEP_RULES), 1, 0u), EVTEST_OK);
    CHECK(test, failed_with(OTHER, BRIEF_STEP_RULES, RUN_BRIEF_WHY_EXIT));
}

static void t_an_empty_file_of_the_checks_fails_the_compose(ctest_t *test) {
    static const char empty[] = "# Rules\ntree 4b825dc642cb6eb9a060e54bf8d69288fbee4904\n\n\n";
    static const char both[] = "# Rules\ntree 4b825dc642cb6eb9a060e54bf8d69288fbee4904\n\n# Checks\n";
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(RUN, brief_issue_42, brief_issue_42_len) && rules_of(RUN, empty, sizeof empty - 1u));
    CHECK(test, failed_with(RUN, BRIEF_STEP_STORE, RUN_BRIEF_WHY_RULES));
    CHECK_EQ_I64(test, brief_bench_want(OTHER, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(OTHER, brief_issue_42, brief_issue_42_len) && rules_of(OTHER, both, sizeof both - 1u));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_IO_BLOB_PART), 1u);
}

static void t_a_failed_store_ends_the_brief(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, card_and_head(RUN, brief_issue_42, brief_issue_42_len));
    CHECK(test, rules_of(RUN, brief_agents, brief_agents_len));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_IO_BLOB_CLOSE), 1u);
    CHECK_EQ_I64(test, brief_bench_stored(OTHER, IO_STORED_OK, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, brief_bench_stored(RUN, IO_STORED_DISK, 1u), EVTEST_OK);
    CHECK(test, failed_with(RUN, BRIEF_STEP_STORE, RUN_BRIEF_WHY_STORE));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->state == RUN_BRIEF_SLOT_FAILED);
}

static void t_a_restart_fails_the_working_brief(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_output(brief_step_id(RUN, BRIEF_STEP_ISSUE), brief_issue_42, brief_issue_42_len),
                 EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_ISSUE), 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_restart(), EVTEST_OK);
    CHECK(test, brief_bench_kinds(RUN_LOST) >= 1u);
    CHECK(test, failed_with(RUN, BRIEF_STEP_HEAD, RUN_BRIEF_WHY_ENDED));
    CHECK(test, brief_bench_slot(RUN) != NULL && brief_bench_slot(RUN)->state == RUN_BRIEF_SLOT_FAILED);
}

static bool refused_card(uint64_t run_id, const char *json, uint8_t reason) {
    if (!brief_bench_open() || brief_bench_want(run_id, BRIEF_BENCH_ISSUE) != EVTEST_OK) return false;
    if (!card_and_head(run_id, json, strlen(json)) || !rules_of(run_id, brief_agents, brief_agents_len)) return false;
    if (!failed_with(run_id, BRIEF_STEP_STORE, reason)) return false;
    if (brief_bench_kinds(RUN_CLONE_WANTED) != 0u || brief_bench_kinds(RUN_BRIEF_TITLED) != 0u) return false;
    return brief_bench_kinds(RUN_IO_BLOB_PART) == 0u && brief_bench_kinds(RUN_IO_BLOB_CLOSE) == 0u;
}

static void t_outsiders_and_pulls_fail_at_store(ctest_t *test) {
    static const char none_card[] = "{\"title\":\"t\",\"author_association\":\"NONE\",\"pull_request\":false,"
                                    "\"body\":\"## Done when\\n- one\\n\"}";
    static const char contrib_card[] = "{\"title\":\"t\",\"author_association\":\"CONTRIBUTOR\",\"pull_request\":false,"
                                       "\"body\":\"## Done when\\n- one\\n\"}";
    static const char missing_card[] = "{\"title\":\"t\",\"pull_request\":false,\"body\":\"## Done when\\n- one\\n\"}";
    static const char pull_card[] = "{\"title\":\"t\",\"author_association\":\"MEMBER\",\"pull_request\":true,"
                                    "\"body\":\"## Done when\\n- one\\n\"}";
    CHECK(test, refused_card(RUN, none_card, RUN_BRIEF_WHY_OUTSIDER));
    CHECK(test, refused_card(OTHER, contrib_card, RUN_BRIEF_WHY_OUTSIDER));
    CHECK(test, refused_card(THIRD, missing_card, RUN_BRIEF_WHY_OUTSIDER));
    CHECK(test, refused_card(RUN, pull_card, RUN_BRIEF_WHY_PULL));
}

static bool folded(uint8_t step, uint8_t reason) {
    const run_brief_slot *slot;
    if (!brief_bench_open() || brief_bench_want(RUN, BRIEF_BENCH_ISSUE) != EVTEST_OK) return false;
    if (brief_bench_failed(RUN, step, reason) != EVTEST_OK || brief_bench_restart() != EVTEST_OK) return false;
    slot = brief_bench_slot(RUN);
    if (slot == NULL) return false;
    if (reason <= OLD_TAKES_NO_SLOT) return slot->step == 0u && slot->why == RUN_BRIEF_WHY_ENDED;
    return slot->state == RUN_BRIEF_SLOT_FAILED && slot->step == step && slot->why == reason;
}

static void t_the_failures_of_an_old_log_keep_their_meaning(ctest_t *test) {
    static const uint8_t reasons[] = {
        0, RUN_BRIEF_WHY_BAD, RUN_BRIEF_WHY_TAKEN, RUN_BRIEF_WHY_FULL, RUN_BRIEF_WHY_REFUSED, RUN_BRIEF_WHY_EXIT,
        RUN_BRIEF_WHY_ENDED, RUN_BRIEF_WHY_OUTPUT, RUN_BRIEF_WHY_ISSUE, RUN_BRIEF_WHY_NO_DONE, RUN_BRIEF_WHY_RULES,
        RUN_BRIEF_WHY_STORE, RUN_BRIEF_WHY_STOPPED, RUN_BRIEF_WHY_OUTSIDER, RUN_BRIEF_WHY_PULL};
    static const uint8_t steps[] = {BRIEF_STEP_ISSUE, BRIEF_STEP_HEAD, BRIEF_STEP_RULES, BRIEF_STEP_STORE, BRIEF_STEP_PUT};
    for (uint8_t reason = 1; reason < sizeof reasons; reason++) {
        CHECK_EQ_U64(test, reasons[reason], reason);
        for (uint8_t step = 0; step < sizeof steps; step++) {
            CHECK_EQ_U64(test, steps[step], step);
            CHECK(test, folded(step, reason));
        }
    }
}

CTEST_SUITE("run_brief_fail",
            {"a_commit_without_the_files_of_the_project_says_so", t_a_commit_without_the_files_of_the_project_says_so},
            {"the_failures_of_an_old_log_keep_their_meaning", t_the_failures_of_an_old_log_keep_their_meaning},
            {"bad_and_duplicate_wants_are_refused", t_bad_and_duplicate_wants_are_refused},
            {"a_failed_step_ends_the_brief", t_a_failed_step_ends_the_brief},
            {"missing_output_fails_the_step", t_missing_output_fails_the_step},
            {"a_bad_card_fails_the_compose", t_a_bad_card_fails_the_compose},
            {"long_rules_fail_the_compose", t_long_rules_fail_the_compose},
            {"an_empty_file_of_the_checks_fails_the_compose", t_an_empty_file_of_the_checks_fails_the_compose},
            {"a_failed_store_ends_the_brief", t_a_failed_store_ends_the_brief},
            {"a_restart_fails_the_working_brief", t_a_restart_fails_the_working_brief},
            {"outsiders_and_pulls_fail_at_store", t_outsiders_and_pulls_fail_at_store})
