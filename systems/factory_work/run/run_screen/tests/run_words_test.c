#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

static const char LETTERS[] = "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW";

enum { SECONDS = 95, TOKENS = 45678, PULL = 812, TOTAL = 31, PASSED = 28 };

typedef void (*say)(core_buf_t *into, const run_screen_sight *sight);

static char room[RUN_SCREEN_WORDS_MAX];

static bool said(say words, const char *want) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    words(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static bool says_part(say words, const char *part) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    words(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && strstr(core_buf_cstr(&text), part) != NULL;
}

static void t_the_status(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_FREE);
    CHECK(test, said(run_screen_say_phase, "") && said(run_screen_say_time, "") && said(run_screen_say_facts, ""));
    row = look_kit_open(RUN_PHASE_RUNNING);
    look_kit_view.now_us = (int64_t)SECONDS * LOOK_KIT_SECOND;
    row->tokens[0] = TOKENS;
    CHECK(test, said(run_screen_say_phase, "Running") && said(run_screen_say_time, "1 min 34 s"));
    CHECK(test, said(run_screen_say_facts, "Issue #576, 46 k tokens"));
    look_kit_view.stopping = 1;
    CHECK(test, said(run_screen_say_phase, "Stopping"));
    row->phase = RUN_PHASE_HARVESTING;
    CHECK(test, said(run_screen_say_phase, "Collecting the result"));
}

static void t_a_run_freed_by_the_factory_says_so(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_DISCARDED);
    CHECK(test, said(run_screen_say_phase, "Discarded"));
    row->pull_state = RUN_PULL_MERGED;
    CHECK(test, said(run_screen_say_phase, "Discarded after the merge"));
    row->phase = RUN_PHASE_DISCARDING;
    CHECK(test, said(run_screen_say_phase, "Discarding after the merge"));
    row->by_hand = 1;
    CHECK(test, said(run_screen_say_phase, "Discarding"));
}

static void t_how_the_agent_ended(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_HARVESTING);
    row->tokens[0] = TOKENS;
    row->outcome = RUN_AGENT_FAILED;
    row->cause = RUN_AGENT_CAUSE_STOPPED;
    CHECK(test, said(run_screen_say_facts, "Issue #576, 46 k tokens, the agent failed (stopped on request)"));
    row->outcome = UINT8_MAX;
    row->cause = UINT8_MAX;
    CHECK(test, said(run_screen_say_facts, "Issue #576, 46 k tokens, the agent an unknown reason (an unknown reason)"));
}

static void t_a_reached_step_limit_is_said(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_HARVESTING);
    row->tokens[0] = TOKENS;
    row->outcome = RUN_AGENT_FAILED;
    row->cause = RUN_AGENT_CAUSE_STOPPED;
    row->step_limit = 150;
    row->halt = RUN_HALT_STEPS;
    CHECK(test, said(run_screen_say_facts, "Issue #576, 46 k tokens, the limit of 150 steps was reached"));
    row->phase = RUN_PHASE_READY;
    CHECK(test, said(run_screen_say_facts, "Issue #576, 46 k tokens, the limit of 150 steps was reached"));
    row->halt = RUN_HALT_PERSON;
    CHECK(test, !says_part(run_screen_say_facts, "was reached"));
}

static void t_a_kept_container_is_said(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_HARVESTING);
    row->stage = RUN_STAGE_HARVEST;
    row->reason = RUN_PATCH_WHY_CONTAINER;
    CHECK(test, says_part(run_screen_say_why, "nothing new starts: the agent's container could not be removed."));
    CHECK(test, says_part(run_screen_say_why, "tries again every 30 seconds"));
}

static void t_why_a_button_is_off(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_FREE);
    CHECK(test, said(run_screen_say_why, ""));
    row = look_kit_open(RUN_PHASE_PREPARING);
    CHECK(test, said(run_screen_say_why, ""));
    row->base[0] = 'a';
    CHECK(test, said(run_screen_say_why, ""));
    row = look_kit_open(RUN_PHASE_READY);
    CHECK(test, said(run_screen_say_why, ""));
    row->verdict = RUN_PATCH_LINK;
    CHECK(test, said(run_screen_say_why, "Publish is off: the patch has a symbolic link."
                          " Retry starts the issue again, Discard removes the files of this run."));
    (void)look_kit_open(RUN_PHASE_DISCARDED);
    CHECK(test, said(run_screen_say_why, "The files of the run are gone: only Retry is left."));
}

static void t_a_failed_discard_is_said_where_publish_stays(ctest_t *test) {
    static const uint8_t phases[] = {RUN_PHASE_READY, RUN_PHASE_PUBLISHED};
    for (size_t index = 0; index < sizeof phases / sizeof phases[0]; index++) {
        run_ledger_row *row = look_kit_open(phases[index]);
        row->stage = RUN_STAGE_DISCARD;
        row->reason = RUN_WHY_EXIT;
        CHECK(test, says_part(run_screen_say_why, "Discarding failed: a program failed."));
    }
}

static bool failed_by(uint8_t stage, uint8_t reason, const char *want) {
    run_ledger_row *row = look_kit_open(stage == RUN_STAGE_PUBLISH ? RUN_PHASE_READY : RUN_PHASE_FAILED);
    row->stage = stage;
    row->reason = reason;
    return said(run_screen_say_why, want);
}

static void t_the_scan_and_the_hash_in_words(ctest_t *test) {
    CHECK(test, failed_by(RUN_STAGE_HARVEST, RUN_PATCH_WHY_SECRET,
                          "Publish is off, collecting the result failed: the model key is in the patch or in the report."
                          " Retry starts the issue again, Discard removes the files of this run."));
    CHECK(test, failed_by(RUN_STAGE_HARVEST, RUN_PATCH_WHY_UNCHECKED,
                          "Publish is off, collecting the result failed: the patch and the report could not be checked for "
                          "the model key."
                          " Retry starts the issue again, Discard removes the files of this run."));
    CHECK(test, failed_by(RUN_STAGE_PUBLISH, RUN_WHY_CONTENT,
                          "Publishing failed: this is not the patch or the report that was checked, or it is not good any "
                          "more."));
    CHECK(test, failed_by(RUN_STAGE_PUBLISH, RUN_WHY_DIFFERENT,
                          "Publishing failed: the change does not equal the patch that was shown."));
    CHECK(test, failed_by(RUN_STAGE_PUBLISH, RUN_WHY_PIECES,
                          "Publishing failed: the comparison with the patch was cut short, publish again."));
    CHECK(test, failed_by(RUN_STAGE_PUBLISH, RUN_WHY_BRANCH,
                          "Publishing failed: the branch on the server was moved or does not stand on the base of the run."));
    CHECK(test, failed_by(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_NO_DONE,
                          "Publish is off, writing the brief failed: the issue has no \"Done when\" list."
                          " Retry starts the issue again, Discard removes the files of this run."));
    CHECK(test, failed_by(RUN_STAGE_CLONE, RUN_WHY_EXIT, "Publish is off, cloning failed: a program failed."
                          " Retry starts the issue again, Discard removes the files of this run."));
    CHECK(test, failed_by(UINT8_MAX, UINT8_MAX, "Publish is off, the run failed: an unknown reason."
                          " Retry starts the issue again, Discard removes the files of this run."));
}

static void t_the_scan_before_the_push_in_words(ctest_t *test) {
    run_ledger_row *row;
    CHECK(test, failed_by(RUN_STAGE_PUBLISH, RUN_WHY_UNCHECKED,
                          "Publishing failed: the patch or the text of the pull request could not be checked for the model key, publish again."));
    row = look_kit_open(RUN_PHASE_READY);
    row->refused = RUN_WHY_SECRET;
    row->stage = RUN_STAGE_DISCARD;
    row->reason = RUN_WHY_STORE;
    CHECK(test, said(run_screen_say_why, "Publish is off, publishing failed: the patch or the text of the pull request contains the model key."
                                         " Retry starts the issue again, Discard removes the files of this run."
                                         " Discarding failed: a stored file is gone or could not be kept."));
}

static void t_a_refused_press_is_explained(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    CHECK(test, said(run_screen_say_answer, ""));
    look_kit_view.verb = RUN_VERB_START;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    CHECK(test, said(run_screen_say_answer, "Start was refused: another run is going."));
    look_kit_view.answer = RUN_ANSWER_BAD_ISSUE;
    CHECK(test, said(run_screen_say_answer, "Start was refused: the issue number must have 1 to 8 digits."));
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    CHECK(test, said(run_screen_say_answer, "Publish was refused: that run is not in a state for it any more."));
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    CHECK(test, said(run_screen_say_answer, "Publish was refused: the patch was only just opened, or a part of it was not. Look at it and press again."));
}

static void t_the_refused_run_is_kept_from_the_answer(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->verdict = RUN_PATCH_GOOD;
    ev_head head = {0};
    run_answered answered = {.run_id = row->run_id, .verb = RUN_VERB_DISCARD, .source = RUN_SOURCE_SCREEN, .answer = RUN_ANSWER_UNREAD};
    run_screen_view_on_answered(&look_kit_view, &head, &answered);
    CHECK(test, said(run_screen_say_answer, "Discard was refused: its patch can still be published and was only just opened, or is not open. "
                                         "Look at it and press again."));
}

static void t_a_press_on_a_moved_page_is_explained(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    look_kit_view.verb = RUN_VERB_RETRY;
    CHECK(test, said(run_screen_say_answer, "Retry was refused: the page had just changed. Press again."));
    look_kit_view.verb = RUN_VERB_START;
    CHECK(test, said(run_screen_say_answer, "Start was refused: the page had just changed. Press again."));
    look_kit_view.verb = RUN_VERB_DISCARD;
    CHECK(test, said(run_screen_say_answer, "Discard was refused: the page had just changed. Press again."));
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->verdict = RUN_PATCH_GOOD;
    look_kit_view.refused_run = row->run_id;
    look_kit_view.verb = RUN_VERB_DISCARD;
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    CHECK(test, said(run_screen_say_answer, "Discard was refused: its patch can still be published and was only just opened, or is not open. "
                                         "Look at it and press again."));
    look_kit_view.answer = RUN_ANSWER_UNREAD + 1u;
    CHECK(test, said(run_screen_say_answer, ""));
    look_kit_view.answer = UINT8_MAX;
    CHECK(test, said(run_screen_say_answer, ""));
}

static void t_the_issue_list_says_its_state(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_list("576\tREADME\n", 1u);
    CHECK(test, said(run_screen_say_listing, "No run yet: choose an issue and press Start. Open issues listed: 1."));
    (void)look_kit_open(RUN_PHASE_READY);
    look_kit_list("576\tREADME\n", 1u);
    CHECK(test, said(run_screen_say_listing, "Open issues listed: 1."));
    look_kit_issues.count = LISTING_ROWS_MAX;
    CHECK(test, said(run_screen_say_listing, "Open issues listed: 20, and 20 more. To start one of those, type its number."));
    look_kit_issues.count = 1u;
    look_kit_issues.reason = RUN_WHY_EXIT;
    CHECK(test, said(run_screen_say_listing, "The open issues could not be read: a program failed. Open issues listed: 1."));
    look_kit_issues.asking = 1;
    CHECK(test, said(run_screen_say_listing, "Reading the open issues."));
    (void)look_kit_open(RUN_PHASE_RUNNING);
    CHECK(test, said(run_screen_say_listing, "One run is at work. The form and the open issues come back here when it has ended."));
}

static bool aged(int64_t seconds, const char *want) {
    char line[128];
    look_kit_issues.at_us = LOOK_KIT_SECOND;
    look_kit_view.now_us = LOOK_KIT_SECOND + seconds * LOOK_KIT_SECOND;
    (void)snprintf(line, sizeof line, "Open issues listed: 1. Read %s.", want);
    return said(run_screen_say_listing, line);
}

static void t_the_issue_list_says_its_age(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_READY);
    look_kit_list("576\tREADME\n", 1u);
    CHECK(test, aged(-5, "just now") && aged(59, "just now") && aged(60, "more than a minute ago"));
    CHECK(test, aged(300, "more than 5 minutes ago") && aged(900, "more than 15 minutes ago"));
    CHECK(test, aged(3599, "more than 15 minutes ago") && aged(3600, "more than an hour ago"));
}

static void t_the_result_and_the_pull_request(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_RUNNING);
    CHECK(test, said(run_screen_say_result, "") && said(run_screen_say_pull, ""));
    row = look_kit_open(RUN_PHASE_PUBLISHED);
    row->files = 3;
    row->added = 120;
    row->removed = 4;
    row->has_report = 1;
    row->pull = PULL;
    row->pull_state = RUN_PULL_OPEN;
    CHECK(test, said(run_screen_say_result, "3 files, +120 -4, patch check passed, with a report"));
    CHECK(test, said(run_screen_say_pull, "Pull request #812 open: https://github.com/SimpleSoftwareOrg/jui/pull/812"));
    row->total = TOTAL;
    row->passed = PASSED;
    CHECK(test, said(run_screen_say_pull, "Pull request #812 open, 28 of 31 checks passed: https://github.com/SimpleSoftwareOrg/jui/pull/812"));
    row->failed = 1;
    CHECK(test, said(run_screen_say_pull, "Pull request #812 open, 28 of 31 checks passed, 1 failed: https://github.com/SimpleSoftwareOrg/jui/pull/812"));
}

static void t_the_answers_stand_beside_the_patch(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->files = 3;
    row->added = 120;
    row->removed = 4;
    row->has_report = 1;
    row->patch_bytes = 1;
    memset(row->patch, UINT8_MAX, sizeof row->patch);
    CHECK(test, said(run_screen_say_result, "3 files, +120 -4, patch ffffffff check passed, with a report. No answers to the Done-when "
                                            "items were read from the agent's report"));
    row->met = 5;
    row->not_met = 1;
    row->not_checked = 2;
    CHECK(test, said(run_screen_say_result, "3 files, +120 -4, patch ffffffff check passed, with a report. The agent says: 5 met, 1 not "
                                            "met, 2 not checked"));
    row->has_report = 0;
    CHECK(test, said(run_screen_say_result, "3 files, +120 -4, patch ffffffff check passed, without a report"));
}

static void t_a_conflict_is_said_while_the_request_is_open(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_PUBLISHED);
    row->pull = PULL;
    row->pull_state = RUN_PULL_OPEN;
    row->merge = RUN_MERGE_CONFLICT;
    CHECK(test, said(run_screen_say_pull, "Pull request #812 open, conflicts with main: https://github.com/SimpleSoftwareOrg/jui/pull/812"));
    row->total = TOTAL;
    row->passed = PASSED;
    CHECK(test, said(run_screen_say_pull, "Pull request #812 open, conflicts with main, 28 of 31 checks passed: "
                                          "https://github.com/SimpleSoftwareOrg/jui/pull/812"));
    row->merge = RUN_MERGE_UNKNOWN;
    CHECK(test, said(run_screen_say_pull, "Pull request #812 open, 28 of 31 checks passed: https://github.com/SimpleSoftwareOrg/jui/pull/812"));
    row->merge = RUN_MERGE_CONFLICT;
    row->pull_state = RUN_PULL_MERGED;
    CHECK(test, said(run_screen_say_pull, "Pull request #812 merged, 28 of 31 checks passed: https://github.com/SimpleSoftwareOrg/jui/pull/812"));
}

static void t_a_patch_that_was_not_good(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->files = 1;
    row->verdict = RUN_PATCH_LINK;
    CHECK(test, said(run_screen_say_result, "1 file, +0 -0, patch check failed, without a report"));
    (void)look_kit_open(RUN_PHASE_PUBLISHED);
    CHECK(test, said(run_screen_say_why, "This run has its pull request. Discard removes its local files only; the pull "
                                         "request and its branch stay."));
}

static bool ends_as(uint8_t outcome, uint8_t cause, const char *want) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->outcome = outcome;
    row->cause = cause;
    row->verdict = RUN_PATCH_EMPTY;
    return said(run_screen_say_phase, want);
}

static void t_a_run_without_a_usable_patch_is_not_ready(ctest_t *test) {
    CHECK(test, ends_as(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, "Crashed: the factory was restarted"));
    CHECK(test, said(run_screen_say_facts, "Issue #576, 0 tokens"));
    CHECK(test, said(run_screen_say_result, "No files changed, without a report"));
    CHECK(test, said(run_screen_say_why, "Publish is off: the patch is empty. Retry starts the issue again, Discard removes "
                                         "the files of this run."));
    CHECK(test, ends_as(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED, "Stopped"));
    CHECK(test, ends_as(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_SIGNAL, "Crashed"));
    CHECK(test, ends_as(RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL, "Ran out of time"));
    CHECK(test, ends_as(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_EXIT, "The agent failed"));
    CHECK(test, ends_as(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE, "Ended without changes"));
}

static bool file_is(const char *row, const char *want) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_file(&text, core_str_from_cstr(row));
    return strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_a_file_row(ctest_t *test) {
    CHECK(test, file_is("M 10 2 README.md", "M +10 -2 README.md"));
    CHECK(test, file_is("A+x 1 0 tools/a b.sh", "A+x +1 -0 tools/a b.sh"));
    CHECK(test, file_is("odd", "odd"));
    CHECK(test, file_is("A 1 0 a234567b234567890c234567890d234567890f2345678/x", "A +1 -0 a234567b234567890c234567890d234567890f2345678/x"));
    CHECK(test, file_is("A 1 0 a234567b234567890c234567890d234567890f23456789/xy", "A +1 -0 ...567b234567890c234567890d234567890f23456789/xy"));
    CHECK(test, file_is("", ""));
    CHECK(test, file_is("M 1 1 \x1b[2J\xff", "M +1 -1 ?[2J?"));
}

static bool title_is(uint32_t letters, const char *end, uint32_t kept, const char *dots) {
    static char title[LISTING_TITLE_MAX + 1];
    static char want[LISTING_TITLE_MAX + 1];
    core_buf_t text;
    (void)snprintf(title, sizeof title, "%.*s%s", (int)letters, LETTERS, end);
    (void)snprintf(want, sizeof want, "%.*s%s", (int)kept, LETTERS, dots);
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_title(&text, core_str_from_cstr(title));
    return strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_a_long_title_is_cut_between_letters(ctest_t *test) {
    CHECK(test, title_is(80, "", 80, "") && title_is(81, "", 77, "..."));
    CHECK(test, title_is(78, "\xd0\xb9", 78, "\xd0\xb9") && title_is(76, "\xd0\xb9\xd0\xb9\xd0\xb9", 76, "..."));
    CHECK(test, title_is(75, "\xd0\xb9\xd0\xb9\xd0\xb9", 75, "\xd0\xb9..."));
}

static void t_fewer_issues_beside_earlier_runs(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_PUBLISHED);
    look_kit_list("576\tREADME\n", LISTING_ROWS_MAX);
    CHECK_EQ_U64(test, run_screen_issues_shown(&look_kit_sight), RUN_SCREEN_ISSUES_MAX);
    look_kit_ledger.rows[1] = look_kit_ledger.rows[0];
    look_kit_ledger.used = 2;
    CHECK_EQ_U64(test, run_screen_issues_shown(&look_kit_sight), RUN_SCREEN_ISSUES_FEW);
    CHECK(test, said(run_screen_say_listing, "Open issues listed: 12, and 28 more. To start one of those, type its number."));
}

static run_ledger_row earlier_row;

static void set_earlier(uint32_t issue, uint8_t phase, uint32_t files) {
    memset(&earlier_row, 0, sizeof earlier_row);
    earlier_row.issue = issue;
    earlier_row.phase = phase;
    earlier_row.files = (uint16_t)files;
}

static void t_an_earlier_run_says_why(ctest_t *test) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    set_earlier(566, RUN_PHASE_READY, 3);
    earlier_row.verdict = RUN_PATCH_BINARY;
    earlier_row.added = 9;
    run_screen_say_earlier(&text, &look_kit_sight, &earlier_row);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "#566, The patch was refused: a binary file or unprintable bytes, 3 files, +9 -0");
    set_earlier(566, RUN_PHASE_FAILED, 0);
    earlier_row.stage = RUN_STAGE_CLONE;
    earlier_row.reason = RUN_WHY_EXIT;
    core_buf_truncate(&text, 0);
    run_screen_say_earlier(&text, &look_kit_sight, &earlier_row);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "#566, Failed: a step failed");
}

static bool earlier_says(const char *want) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_earlier(&text, &look_kit_sight, &earlier_row);
    return strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_an_earlier_run_says_a_failed_discard(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_FREE);
    set_earlier(566, RUN_PHASE_PUBLISHED, 0);
    earlier_row.pull = 812;
    CHECK(test, earlier_says("#566, Published, pull request #812"));
    earlier_row.stage = RUN_STAGE_DISCARD;
    earlier_row.reason = RUN_WHY_EXIT;
    CHECK(test, earlier_says("#566, Published, discard failed, pull request #812"));
    earlier_row.phase = RUN_PHASE_READY;
    earlier_row.pull = 0;
    CHECK(test, earlier_says("#566, Ready, discard failed"));
    earlier_row.phase = RUN_PHASE_DISCARDING;
    CHECK(test, earlier_says("#566, Discarding"));
}

static void t_a_run_has_the_title_of_its_issue(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    look_kit_list("566\tA title of more than forty letters is cut here\n576\tREADME\n", 2u);
    CHECK(test, said(run_screen_say_facts, "Issue #576 README, 0 tokens"));
    set_earlier(566, RUN_PHASE_READY, 0);
    CHECK(test, earlier_says("#566 A title of more than forty letters is..., Ready"));
    set_earlier(567, RUN_PHASE_READY, 0);
    CHECK(test, earlier_says("#567, Ready"));
}

static void t_a_title_is_cleaned_like_the_published_one(ctest_t *test) {
    static const char title[] = "One\nTwo\tThree\xE2\x80\xAE.";
    run_ledger_row *row = look_kit_open(RUN_PHASE_RUNNING);
    row->title_bytes = sizeof title - 1u;
    memcpy(row->title, title, sizeof title - 1u);
    CHECK(test, said(run_screen_say_facts, "Issue #576 One Two Three., 0 tokens"));
}

static bool unfinished_is(uint8_t outcome, uint8_t cause, const char *phase, const char *line) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    core_buf_t text;
    row->outcome = outcome;
    row->cause = cause;
    if (!said(run_screen_say_phase, phase)) return false;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_earlier(&text, &look_kit_sight, row);
    return strcmp(core_buf_cstr(&text), line) == 0;
}

static void t_a_ready_run_says_that_its_agent_did_not_finish(ctest_t *test) {
    CHECK(test, unfinished_is(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EXIT, "Ready, but the agent crashed", "#576, Ready, agent crashed"));
    CHECK(test, unfinished_is(RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL, "Ready, but the agent ran out of time", "#576, Ready, agent ran out of time"));
    CHECK(test, unfinished_is(RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA, "Ready, but the model's limit is reached",
                              "#576, Ready, model's limit is reached"));
    CHECK(test, says_part(run_screen_say_facts, ", the agent stopped (the model's limit is reached)"));
    CHECK(test, unfinished_is(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_EXIT, "Ready, but the agent failed", "#576, Ready, agent failed"));
    CHECK(test, unfinished_is(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED, "Ready, but the agent was stopped", "#576, Ready, agent was stopped"));
    CHECK(test, unfinished_is(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, "Ready, but the factory was restarted", "#576, Ready, factory was restarted"));
    CHECK(test, unfinished_is(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE, "Ready", "#576, Ready"));
}

static bool earlier_is(uint8_t phase, uint32_t pull, const char *want) {
    core_buf_t text;
    set_earlier(570, phase, 3);
    earlier_row.added = 12;
    earlier_row.removed = 4;
    earlier_row.pull = pull;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_earlier(&text, &look_kit_sight, &earlier_row);
    return strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_an_earlier_run_in_one_line(ctest_t *test) {
    CHECK(test, earlier_is(RUN_PHASE_READY, 0, "#570, Ready, 3 files, +12 -4"));
    CHECK(test, earlier_is(RUN_PHASE_PUBLISHED, 809, "#570, Published, pull request #809"));
    CHECK(test, earlier_is(RUN_PHASE_FAILED, 0, "#570, Failed: unknown reason, 3 files, +12 -4"));
    CHECK(test, earlier_is(UINT8_MAX, 0, "#570, , 3 files, +12 -4"));
}

CTEST_SUITE("run_words",
            {"a_reached_step_limit_is_said", t_a_reached_step_limit_is_said},
            {"a_run_freed_by_the_factory_says_so", t_a_run_freed_by_the_factory_says_so},
            {"the_status", t_the_status},
            {"how_the_agent_ended", t_how_the_agent_ended},
            {"why_a_button_is_off", t_why_a_button_is_off},
            {"a_kept_container_is_said", t_a_kept_container_is_said},
            {"a_failed_discard_is_said_where_publish_stays", t_a_failed_discard_is_said_where_publish_stays},
            {"the_scan_and_the_hash_in_words", t_the_scan_and_the_hash_in_words},
            {"the_scan_before_the_push_in_words", t_the_scan_before_the_push_in_words},
            {"a_refused_press_is_explained", t_a_refused_press_is_explained},
            {"the_refused_run_is_kept_from_the_answer", t_the_refused_run_is_kept_from_the_answer},
            {"a_press_on_a_moved_page_is_explained", t_a_press_on_a_moved_page_is_explained},
            {"the_issue_list_says_its_age", t_the_issue_list_says_its_age},
            {"the_issue_list_says_its_state", t_the_issue_list_says_its_state},
            {"the_result_and_the_pull_request", t_the_result_and_the_pull_request},
            {"the_answers_stand_beside_the_patch", t_the_answers_stand_beside_the_patch},
            {"a_conflict_is_said_while_the_request_is_open", t_a_conflict_is_said_while_the_request_is_open},
            {"a_patch_that_was_not_good", t_a_patch_that_was_not_good},
            {"a_run_without_a_usable_patch_is_not_ready", t_a_run_without_a_usable_patch_is_not_ready},
            {"fewer_issues_beside_earlier_runs", t_fewer_issues_beside_earlier_runs},
            {"a_run_has_the_title_of_its_issue", t_a_run_has_the_title_of_its_issue},
            {"a_title_is_cleaned_like_the_published_one", t_a_title_is_cleaned_like_the_published_one},
            {"an_earlier_run_says_a_failed_discard", t_an_earlier_run_says_a_failed_discard},
            {"an_earlier_run_says_why", t_an_earlier_run_says_why},
            {"a_ready_run_says_that_its_agent_did_not_finish", t_a_ready_run_says_that_its_agent_did_not_finish},
            {"an_earlier_run_in_one_line", t_an_earlier_run_in_one_line},
            {"a_file_row", t_a_file_row},
            {"a_long_title_is_cut_between_letters", t_a_long_title_is_cut_between_letters})
