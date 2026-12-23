#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

enum { NOW_S = 1700000000, SECOND_US = 1000000, LONG_LINE = 1000 };

enum { PATCH_HOLDS_KEY = 10, PATCH_NOT_CHECKED = 11 };

static const int64_t now_us = (int64_t)NOW_S * SECOND_US;
static const char base_hex[] = "0123456789abcdef0123456789abcdef01234567";
static char room[RUN_TOOLS_TEXT_BYTES];
static core_buf_t text;
static run_issues_book list;
static run_ledger_book book;
static run_tools_patch patch;
static run_view screen;

static void fresh(void) {
    (void)core_buf_init(&text, room, sizeof room);
}

static bool reads(const char *want) {
    return !core_buf_overflow(&text) && core_str_eq(core_buf_str(&text), core_str_from_cstr(want));
}

static bool holds(const char *part) {
    return !core_buf_overflow(&text) && core_str_find(core_buf_str(&text), core_str_from_cstr(part)) != CORE_NPOS;
}

static const run_ledger_row full_row = {.run_id = 1234, .asked_us = (int64_t)NOW_S * SECOND_US - 900ll * SECOND_US,
    .ended_us = (int64_t)NOW_S * SECOND_US - 436ll * SECOND_US,
    .tokens = {1, 22, 333, 4444, 55555}, .cost_micro = 1020304, .issue = 576,
    .wall_limit_ms = 3600000, .added = 120, .removed = 4, .patch_bytes = 5321, .pull = 812,
    .files = 3, .total = 31, .passed = 28, .failed = 1, .phase = RUN_PHASE_PUBLISHED,
    .outcome = RUN_AGENT_SUCCESS, .pull_state = RUN_PULL_OPEN, .has_report = 1, .met = 5, .not_met = 1, .not_checked = 2};

static void t_issues_are_listed_with_their_age(ctest_t *test) {
    static const char rows[] = "576\tREADME claims\n618\tLayout marker\n";
    memset(&list, 0, sizeof list);
    list.at_us = now_us - 300ll * SECOND_US;
    list.count = 2;
    list.text_bytes = sizeof rows - 1u;
    memcpy(list.text, rows, sizeof rows - 1u);
    fresh();
    run_tools_say_issues(&text, &list, now_us);
    CHECK(test, reads("2 open issues with the factory's label, read 300 s ago\nissue 576: README claims\nissue 618: Layout marker"));
    list.at_us -= SECOND_US;
    list.reason = RUN_WHY_EXIT;
    fresh();
    run_tools_say_issues(&text, &list, now_us);
    CHECK(test, reads("2 open issues with the factory's label, read 301 s ago\nissue 576: README claims\nissue 618: Layout marker\n"
                      "the last reading failed: a step failed\nrefreshing, ask again"));
}

__attribute__((noinline)) static void put_full_row(run_ledger_row *row) {
    *row = full_row;
    memcpy(row->base, base_hex, sizeof row->base);
}

static void t_no_issues_says_ask_again(ctest_t *test) {
    memset(&list, 0, sizeof list);
    fresh();
    run_tools_say_issues(&text, &list, now_us);
    CHECK(test, reads("the issues are not read yet\nrefreshing, ask again"));
    list.at_us = now_us;
    fresh();
    run_tools_say_issues(&text, &list, now_us);
    CHECK(test, reads("0 open issues with the factory's label, read 0 s ago\nrefreshing, ask again"));
}

static void put_two_ended_rows(void) {
    book.rows[1] = (run_ledger_row){.run_id = 1300, .issue = 7, .phase = RUN_PHASE_FAILED, .stage = RUN_STAGE_CLONE,
                                    .reason = RUN_CLONE_WHY_STOPPED, .asked_us = now_us, .ended_us = now_us + SECOND_US};
    book.rows[2] = (run_ledger_row){.run_id = 1400, .issue = 8, .phase = RUN_PHASE_READY, .outcome = RUN_AGENT_FAILED,
                                    .files = 1, .added = 1, .verdict = RUN_PATCH_DENIED_PATH, .asked_us = now_us - SECOND_US};
}

static void t_runs_are_one_line_each(ctest_t *test) {
    memset(&book, 0, sizeof book);
    fresh();
    run_tools_say_runs(&text, &book, now_us);
    CHECK(test, reads("no runs"));
    book.used = 3;
    put_full_row(&book.rows[0]);
    put_two_ended_rows();
    fresh();
    run_tools_say_runs(&text, &book, now_us);
    CHECK(test, reads("run 1400: issue 8, agent failed, 1 file +1 -0, patch refused (a denied path), 1 s\n"
                      "run 1300: issue 7, failed at clone (stopped by order), 1 s\n"
                      "run 1234: issue 576, published, success, 3 files +120 -4, 464 s, #812 open 28/31"));
}

static void t_a_conflict_is_told_while_the_pull_is_open(ctest_t *test) {
    run_tools_row_view view = {.row = &book.rows[0], .patch = NULL, .now_us = now_us};
    memset(&book, 0, sizeof book);
    book.used = 1;
    put_full_row(&book.rows[0]);
    book.rows[0].merge = RUN_MERGE_CONFLICT;
    fresh();
    run_tools_say_runs(&text, &book, now_us);
    CHECK(test, holds("464 s, #812 open, conflicts with main, 28/31"));
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds("\npull request: #812 open, conflicts with main, checks: 28 of 31 passed, 1 failed\n"));
    book.rows[0].total = 0;
    fresh();
    run_tools_say_runs(&text, &book, now_us);
    CHECK(test, holds("#812 open, conflicts with main"));
    book.rows[0].pull_state = RUN_PULL_MERGED;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds("#812 merged, checks:") && !holds("conflicts"));
}

static bool state_is(uint8_t outcome, uint8_t cause, const char *want) {
    static run_ledger_row row;
    row = (run_ledger_row){.phase = RUN_PHASE_READY, .outcome = outcome, .cause = cause, .verdict = RUN_PATCH_EMPTY};
    return strcmp(run_tools_state_word(&row), want) == 0;
}

static void t_a_run_without_a_usable_patch_is_not_ready(ctest_t *test) {
    static const run_ledger_row row = {.phase = RUN_PHASE_READY, .outcome = RUN_AGENT_CRASHED,
                                       .cause = RUN_AGENT_CAUSE_LOST};
    CHECK_EQ_STR(test, run_tools_state_word(&row), "ready");
    CHECK(test, state_is(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, "crashed: the factory was restarted"));
    CHECK(test, state_is(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED, "stopped"));
    CHECK(test, state_is(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_SIGNAL, "crashed"));
    CHECK(test, state_is(RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL, "timed out"));
    CHECK(test, state_is(RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA, "the model's limit is reached"));
    CHECK(test, state_is(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_ERROR, "agent failed"));
    CHECK(test, state_is(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE, "ended without changes"));
}

static void t_a_lost_run_in_both_tools(ctest_t *test) {
    static run_ledger_row row;
    row = (run_ledger_row){.run_id = 715, .issue = 576, .phase = RUN_PHASE_READY, .outcome = RUN_AGENT_CRASHED,
                          .cause = RUN_AGENT_CAUSE_LOST, .verdict = RUN_PATCH_EMPTY, .asked_us = now_us};
    run_tools_row_view view = {.row = &row, .patch = NULL, .now_us = now_us};
    memset(&book, 0, sizeof book);
    book.used = 1;
    book.rows[0] = row;
    fresh();
    run_tools_say_runs(&text, &book, now_us);
    CHECK(test, reads("run 715: issue 576, crashed: the factory was restarted, 0 files +0 -0, patch refused (empty), 0 s"));
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("\nstate: crashed: the factory was restarted\n")) !=
                    CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("\npossible now: discard, retry")) != CORE_NPOS);
}

static void t_only_twenty_runs_are_shown(ctest_t *test) {
    memset(&book, 0, sizeof book);
    book.used = RUN_LEDGER_ROWS;
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        book.rows[index] = (run_ledger_row){.run_id = index + 1u, .issue = 1, .phase = RUN_PHASE_DISCARDED};
    }
    fresh();
    run_tools_say_runs(&text, &book, now_us);
    CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("run 45: ")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("run 44: ")) == CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("\n(44 older runs not shown)")) != CORE_NPOS);
}

static void t_a_run_is_shown_in_full(ctest_t *test) {
    static const char rows[] = "M 100 4 README.md\nA 20 0 docs/new file.md\n";
    static run_ledger_row row;
    put_full_row(&row);
    run_tools_row_view view = {.row = &row, .patch = &patch, .now_us = now_us};
    memset(&patch, 0, sizeof patch);
    patch.run_id = row.run_id;
    patch.bytes = sizeof rows - 1u;
    memcpy(patch.rows, rows, sizeof rows - 1u);
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, reads("run: 1234\nissue: 576\nstate: published\ntime: 464 s of at most 3600 s\noutcome: success\n"
                      "cause: none\nexit code: 0\n"
                      "tokens: input 1, output 22, reasoning 333, cache read 4444, cache write 55555\n"
                      "cost: 1.020304 USD\nbase: 0123456789abcdef0123456789abcdef01234567\n"
                      "patch: 3 files +120 -4, 5321 bytes\nreport: yes\nThe agent says: 5 met, 1 not met, 2 not checked\n"
                      "The agent's output was not read: an older version made the run, or too many were open\n"
                      "pull request: #812 open, checks: 28 of 31 passed, 1 failed\npossible now: discard, retry\n"
                      "changed files (A added, M modified, D deleted; lines added, lines removed, path):\n"
                      "M 100 4 README.md\nA 20 0 docs/new file.md\n(1 more files not shown)"));
}

static void t_a_run_without_answers_says_so(ctest_t *test) {
    static run_ledger_row row;
    put_full_row(&row);
    run_tools_row_view view = {.row = &row, .patch = NULL, .now_us = now_us};
    row.met = 0;
    row.not_met = 0;
    row.not_checked = 0;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds("\nreport: yes\nNo answers to the Done-when items were read from the agent's report\n"
                       "The agent's output was not read: an older version made the run, or too many were open\npull request: "));
}

static void t_a_young_run_has_little_to_show(ctest_t *test) {
    static run_ledger_row row;
    row = (run_ledger_row){.run_id = 9, .issue = 5, .phase = RUN_PHASE_PREPARING, .asked_us = now_us};
    run_tools_row_view view = {.row = &row, .patch = NULL, .now_us = now_us + 2ll * SECOND_US};
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, reads("run: 9\nissue: 5\nstate: preparing\ntime: 2 s\n"
                      "tokens: input 0, output 0, reasoning 0, cache read 0, cache write 0\ncost: 0.000000 USD\n"
                      "base: none yet\npatch: none\nreport: no\npull request: none\npossible now: stop\n"
                      "still working: ask again in about 30 s"));
}

static void t_a_reached_step_limit_is_the_cause(ctest_t *test) {
    static run_ledger_row row;
    put_full_row(&row);
    run_tools_row_view view = {.row = &row, .patch = NULL, .now_us = now_us};
    row.step_limit = 150;
    row.halt = RUN_HALT_STEPS;
    row.outcome = RUN_AGENT_FAILED;
    row.cause = RUN_AGENT_CAUSE_STOPPED;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds(" s of at most 3600 s\nstep limit: 150\n"));
    CHECK(test, holds("\ncause: the limit of 150 steps was reached\nexit code: "));
    row.halt = RUN_HALT_PERSON;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds("\nstep limit: 150\n") && !holds("was reached"));
}

static void t_tokens_without_a_cost_are_not_called_free(ctest_t *test) {
    static run_ledger_row row;
    put_full_row(&row);
    run_tools_row_view view = {.row = &row, .patch = NULL, .now_us = now_us};
    row.cost_micro = 0;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds("cache write 55555\ncost: the provider reports no cost\nbase: "));
    memset(row.tokens, 0, sizeof row.tokens);
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds("cache write 0\ncost: 0.000000 USD\nbase: "));
}

static void t_files_of_another_run_are_not_shown(ctest_t *test) {
    static run_ledger_row row;
    put_full_row(&row);
    run_tools_row_view view = {.row = &row, .patch = &patch, .now_us = now_us};
    memset(&patch, 0, sizeof patch);
    patch.run_id = 1;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("changed files: kept for the newest result only")) !=
                    CORE_NPOS);
    view.row = NULL;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, reads("no such run"));
}

static void t_a_patch_with_the_key_is_named_in_words(ctest_t *test) {
    static run_ledger_row row;
    row = (run_ledger_row){.run_id = 9, .issue = 5, .phase = RUN_PHASE_FAILED, .stage = RUN_STAGE_HARVEST,
                          .reason = PATCH_HOLDS_KEY};
    run_tools_row_view view = {.row = &row, .patch = NULL, .now_us = now_us};
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, core_str_starts_with(core_buf_str(&text), core_str_from_cstr(
        "run: 9\nissue: 5\nstate: failed at harvest (the patch or the report contains the model key)\n")));
    row.reason = PATCH_NOT_CHECKED;
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, core_str_starts_with(core_buf_str(&text), core_str_from_cstr(
        "run: 9\nissue: 5\nstate: failed at harvest (the check for the model key could not be done)\n")));
}

static void hold_log(const char *lines, uint32_t count) {
    memset(&screen, 0, sizeof screen);
    screen.run_id = 1234;
    book = (run_ledger_book){.used = 1};
    book.rows[0] = (run_ledger_row){.run_id = 1234, .issue = 5, .phase = RUN_PHASE_RUNNING};
    screen.log_first = 100;
    screen.log_count = count;
    screen.total = 100u + count;
    screen.text_bytes = strlen(lines) & UINT32_MAX;
    memcpy(screen.text, lines, screen.text_bytes);
}

static void t_the_log_says_whether_the_run_works(ctest_t *test) {
    memset(&screen, 0, sizeof screen);
    fresh();
    run_tools_say_log(&text, &screen, &book);
    CHECK(test, reads("no run yet"));
    hold_log("", 0);
    book.rows[0].phase = RUN_PHASE_PREPARING;
    fresh();
    run_tools_say_log(&text, &screen, &book);
    CHECK(test, reads("run 1234: preparing\nno lines yet"));
    hold_log("one\n\ntwo\x1b[0m\n", 3);
    fresh();
    run_tools_say_log(&text, &screen, &book);
    CHECK(test, reads("run 1234: running\nlines 101 to 103 of 103:\none\n\ntwo [0m"));
    book.rows[0].phase = RUN_PHASE_FAILED;
    book.rows[0].outcome = RUN_AGENT_CRASHED;
    book.rows[0].exit_code = 137;
    fresh();
    run_tools_say_log(&text, &screen, &book);
    CHECK(test, reads("run 1234: failed, the agent crashed, exit code 137\nlines 101 to 103 of 103:\none\n\ntwo [0m"));
    book.used = 0;
    fresh();
    run_tools_say_log(&text, &screen, &book);
    CHECK(test, reads("run 1234: not in the list any more\nlines 101 to 103 of 103:\none\n\ntwo [0m"));
}

static void t_a_long_log_keeps_its_newest_whole_lines(ctest_t *test) {
    core_str_t said;
    hold_log("", RUN_OUTPUT_LINES_MAX);
    for (uint32_t line = 0; line < RUN_OUTPUT_LINES_MAX; line++) {
        memset(screen.text + screen.text_bytes, 'a' + (int)(line % 26u), LONG_LINE);
        screen.text_bytes += LONG_LINE;
        screen.text[screen.text_bytes] = '\n';
        screen.text_bytes++;
    }
    fresh();
    run_tools_say_log(&text, &screen, &book);
    said = core_buf_str(&text);
    CHECK(test, !core_buf_overflow(&text));
    CHECK(test, core_str_starts_with(said, core_str_from_cstr("run 1234: running\nlines 118 to 148 of 148:\nrrr")));
    CHECK_EQ_U64(test, said.len, 43u + 31u * (LONG_LINE + 1u) - 1u);
    CHECK(test, said.ptr[said.len - 1u] == 'v' && said.ptr[said.len - LONG_LINE - 1u] == '\n');
}

static bool answers(run_answered answer, const run_ledger_row *row, const char *want) {
    static run_ledger_book one;
    one.used = row == NULL ? 0u : 1u;
    if (row != NULL) one.rows[0] = *row;
    fresh();
    run_tools_say_answer(&text, &answer, &one);
    return reads(want);
}

static void t_taken_orders_have_their_words(ctest_t *test) {
    run_answered answer = {.run_id = 1234, .issue = 576, .answer = RUN_ANSWER_TAKEN, .verb = RUN_VERB_START};
    CHECK(test, answers(answer, NULL, "run 1234 started for issue 576"));
    answer.verb = RUN_VERB_RETRY;
    CHECK(test, answers(answer, NULL, "run 1234 started for issue 576"));
    answer.verb = RUN_VERB_STOP;
    CHECK(test, answers(answer, NULL, "run 1234: stop asked"));
    answer.verb = RUN_VERB_PUBLISH;
    CHECK(test, answers(answer, NULL, "run 1234: publishing"));
    answer.verb = RUN_VERB_DISCARD;
    CHECK(test, answers(answer, NULL, "run 1234: discarding"));
}

static void t_refusals_have_their_words(ctest_t *test) {
    static run_ledger_row row;
    run_answered answer = {.run_id = 1200, .verb = RUN_VERB_PUBLISH, .answer = RUN_ANSWER_BUSY};
    row = (run_ledger_row){.run_id = 1200, .phase = RUN_PHASE_PREPARING};
    CHECK(test, answers(answer, &row, "busy: run 1200 is working"));
    answer.answer = RUN_ANSWER_UNKNOWN_RUN;
    CHECK(test, answers(answer, NULL, "no such run"));
    answer.answer = RUN_ANSWER_WRONG_STATE;
    CHECK(test, answers(answer, &row, "run 1200 is preparing: this is not possible now"));
    row.phase = RUN_PHASE_READY;
    row.verdict = RUN_PATCH_EMPTY;
    CHECK(test, answers(answer, &row, "run 1200: ended without changes, its patch is refused (empty): this is not possible now"));
    answer.answer = RUN_ANSWER_BAD_ISSUE;
    CHECK(test, answers(answer, NULL, "issue must be an integer from 1 to 99999999"));
    answer.answer = RUN_ANSWER_REFUSED;
    CHECK(test, answers(answer, NULL, "refused: a value was not allowed"));
    answer.answer = RUN_ANSWER_BAD_LIMIT;
    CHECK(test, answers(answer, NULL, "refused: minutes go from 1 to 60, steps from 1 to 500"));
}

static void t_a_run_freed_by_the_factory_says_so(ctest_t *test) {
    static run_ledger_row row;
    row = (run_ledger_row){.run_id = 1200, .phase = RUN_PHASE_DISCARDED, .pull = 812, .pull_state = RUN_PULL_MERGED};
    CHECK_EQ_STR(test, run_tools_state_word(&row), "discarded after the merge");
    row.phase = RUN_PHASE_DISCARDING;
    CHECK_EQ_STR(test, run_tools_state_word(&row), "discarding after the merge");
    row.by_hand = 1;
    CHECK_EQ_STR(test, run_tools_state_word(&row), "discarding");
}

static void t_every_word_is_known(ctest_t *test) {
    static run_ledger_row crashed;
    crashed = (run_ledger_row){.outcome = RUN_AGENT_CRASHED, .cause = RUN_AGENT_CAUSE_STOPPED};
    CHECK_EQ_STR(test, run_tools_phase_word(RUN_PHASE_DISCARDED), "discarded");
    CHECK_EQ_STR(test, run_tools_phase_word(RUN_PHASE_DISCARDED + 1), "unknown");
    CHECK_EQ_STR(test, run_tools_outcome_word(&crashed), "crashed");
    CHECK_EQ_STR(test, run_tools_cause_word(RUN_AGENT_CAUSE_SILENT), "no result reported");
    CHECK_EQ_STR(test, run_tools_cause_word(RUN_AGENT_CAUSE_SILENT + 1), "unknown");
    CHECK_EQ_STR(test, run_tools_verdict_word(RUN_PATCH_BAD_MODE), "a bad file mode");
    CHECK_EQ_STR(test, run_tools_pull_word(RUN_PULL_CLOSED), "closed");
    CHECK_EQ_STR(test, run_tools_stage_word(RUN_STAGE_DISCARD), "discard");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_PUBLISH, RUN_WHY_STORE), "lost from the store");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_PUBLISH, RUN_WHY_DIFFERENT),
                 "the change does not equal the patch that was shown");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_PUBLISH, RUN_WHY_PIECES),
                 "the comparison with the patch was cut short, publish again");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_PUBLISH, RUN_WHY_BRANCH),
                 "the branch on the server was moved or does not stand on the base of the run");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_PUBLISH, RUN_WHY_SECRET),
                 "the patch or the text of the pull request contains the model key");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_PUBLISH, RUN_WHY_UNCHECKED),
                 "the patch or the text of the pull request could not be checked for the model key, publish again");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_NO_DONE), "the issue has no Done-when list");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_STORE), "the brief cannot be stored");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_STOPPED), "stopped by order");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_CLONE, RUN_CLONE_WHY_STOPPED), "stopped by order");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_CLONE, RUN_CLONE_WHY_STOPPED + 1), "unknown");
}

static void t_a_full_list_does_not_claim_to_be_all(ctest_t *test) {
    memset(&list, 0, sizeof list);
    list.at_us = now_us;
    list.count = RUN_TOOLS_LIST_MOST;
    fresh();
    run_tools_say_issues(&text, &list, now_us);
    CHECK(test, reads("the newest 40 open issues with the factory's label (there may be more), read 0 s ago"));
    list.count = RUN_TOOLS_LIST_MOST - 1;
    fresh();
    run_tools_say_issues(&text, &list, now_us);
    CHECK(test, reads("39 open issues with the factory's label, read 0 s ago"));
}

static bool run_says(const run_ledger_row *row, const char *part) {
    run_tools_row_view view = {.row = row, .patch = NULL, .now_us = now_us};
    fresh();
    run_tools_say_run(&text, &view);
    return core_str_find(core_buf_str(&text), core_str_from_cstr(part)) != CORE_NPOS;
}

static void t_a_hand_stop_is_not_a_failed_agent(ctest_t *test) {
    static run_ledger_row row = {.run_id = 9, .issue = 5, .phase = RUN_PHASE_READY, .outcome = RUN_AGENT_FAILED,
                          .cause = RUN_AGENT_CAUSE_STOPPED};
    CHECK(test, run_says(&row, "\noutcome: stopped before the end\ncause: stopped by order\n"));
    CHECK(test, !run_says(&row, "agent failed"));
    row.cause = RUN_AGENT_CAUSE_ERROR;
    CHECK(test, run_says(&row, "\noutcome: agent failed\n"));
}

static void t_only_a_run_at_work_says_ask_again(ctest_t *test) {
    static const uint8_t at_work[] = {RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, RUN_PHASE_HARVESTING, RUN_PHASE_PUBLISHING,
                                      RUN_PHASE_DISCARDING};
    static const uint8_t at_rest[] = {RUN_PHASE_READY, RUN_PHASE_PUBLISHED, RUN_PHASE_FAILED, RUN_PHASE_DISCARDED};
    static run_ledger_row row = {.run_id = 9, .issue = 5};
    for (uint32_t index = 0; index < sizeof at_work; index++) {
        row.phase = at_work[index];
        CHECK(test, run_says(&row, "\nstill working: ask again in about 30 s"));
    }
    for (uint32_t index = 0; index < sizeof at_rest; index++) {
        row.phase = at_rest[index];
        CHECK(test, !run_says(&row, "ask again"));
    }
}

static void t_the_brief_author_and_pull_words(ctest_t *test) {
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_OUTSIDER),
                 "the issue was written by someone outside the repository");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_PULL),
                 "the number belongs to a pull request, not to an issue");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_SECRET),
                 "a key or a login token is in the note or in the issue");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_UNCHECKED),
                 "the brief could not be checked for keys and login tokens, try again");
}

static void t_a_brief_that_failed_before_says_the_same(ctest_t *test) {
    static const char *const words[] = {
        "unknown reason",
        "bad input",
        "already taken",
        "no free place",
        "refused",
        "a step failed",
        "a step was ended",
        "unexpected output",
        "the issue cannot be used",
        "the issue has no Done-when list",
        "the rules cannot be read",
        "the brief cannot be stored",
        "stopped by order",
        "the issue was written by someone outside the repository",
        "the number belongs to a pull request, not to an issue"};
    for (uint32_t reason = 0; reason < sizeof words / sizeof words[0]; reason++) {
        CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, reason & UINT8_MAX), words[reason]);
    }
}

CTEST_SUITE("run_tools_text",
            {"a_brief_that_failed_before_says_the_same", t_a_brief_that_failed_before_says_the_same},
            {"the_brief_author_and_pull_words", t_the_brief_author_and_pull_words},
            {"a_reached_step_limit_is_the_cause", t_a_reached_step_limit_is_the_cause},
            {"a_run_freed_by_the_factory_says_so", t_a_run_freed_by_the_factory_says_so},
            {"a_full_list_does_not_claim_to_be_all", t_a_full_list_does_not_claim_to_be_all},
            {"a_hand_stop_is_not_a_failed_agent", t_a_hand_stop_is_not_a_failed_agent},
            {"only_a_run_at_work_says_ask_again", t_only_a_run_at_work_says_ask_again},
            {"issues_are_listed_with_their_age", t_issues_are_listed_with_their_age},
            {"no_issues_says_ask_again", t_no_issues_says_ask_again},
            {"runs_are_one_line_each", t_runs_are_one_line_each},
            {"a_conflict_is_told_while_the_pull_is_open", t_a_conflict_is_told_while_the_pull_is_open},
            {"a_run_without_a_usable_patch_is_not_ready", t_a_run_without_a_usable_patch_is_not_ready},
            {"a_lost_run_in_both_tools", t_a_lost_run_in_both_tools},
            {"only_twenty_runs_are_shown", t_only_twenty_runs_are_shown},
            {"a_run_is_shown_in_full", t_a_run_is_shown_in_full},
            {"a_run_without_answers_says_so", t_a_run_without_answers_says_so},
            {"a_young_run_has_little_to_show", t_a_young_run_has_little_to_show},
            {"tokens_without_a_cost_are_not_called_free", t_tokens_without_a_cost_are_not_called_free},
            {"files_of_another_run_are_not_shown", t_files_of_another_run_are_not_shown},
            {"a_patch_with_the_key_is_named_in_words", t_a_patch_with_the_key_is_named_in_words},
            {"the_log_says_whether_the_run_works", t_the_log_says_whether_the_run_works},
            {"a_long_log_keeps_its_newest_whole_lines", t_a_long_log_keeps_its_newest_whole_lines},
            {"taken_orders_have_their_words", t_taken_orders_have_their_words},
            {"refusals_have_their_words", t_refusals_have_their_words},
            {"every_word_is_known", t_every_word_is_known})
