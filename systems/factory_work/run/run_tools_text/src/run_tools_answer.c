#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

static void say_taken(core_buf_t *text, const run_answered *answer) {
    static const char *const after[] = {"", " started for issue ", ": stop asked", ": publishing", ": discarding",
                                        " started for issue ", ""};
    uint8_t verb = answer->verb <= RUN_VERB_ISSUES ? answer->verb : 0;
    run_tools_put_number(text, "run ", answer->run_id, after[verb]);
    if (verb == RUN_VERB_START || verb == RUN_VERB_RETRY) core_buf_put_u64(text, answer->issue);
}

static void say_cut_off(core_buf_t *text, const run_ledger_book *book, const run_ledger_row *row) {
    run_tools_put(text, run_ledger_never_started(row) ? ", but its agent did not start: " : ", but its agent was cut off, so its work may be half done: ");
    run_tools_put(text, run_ledger_goes_on(book, row) ? "try again with a note (factory_again), retry or discard it" : "retry or discard it");
}

static bool say_published_after(core_buf_t *text, const run_ledger_book *book, uint64_t run_id) {
    const run_ledger_row *later = run_ledger_published_after(book, run_id);
    if (later == NULL) return false;
    run_tools_put_number(text, ": publish is not possible, run ", later->run_id, ", which went on from it, is published");
    return true;
}

static void say_state_now(core_buf_t *text, const run_answered *answer, const run_ledger_book *book) {
    const run_ledger_row *row = run_ledger_find(book, answer->run_id);
    bool ended = run_ledger_ending(row) != RUN_ENDING_NONE;
    run_tools_put_number(text, "run ", answer->run_id, ended ? ": " : " is ");
    run_tools_put(text, row == NULL ? "gone" : run_tools_state_word(row));
    if (answer->verb == RUN_VERB_PUBLISH && say_published_after(text, book, answer->run_id)) return;
    if (answer->verb == RUN_VERB_PUBLISH && run_ledger_half_done(row)) {
        say_cut_off(text, book, row);
        return;
    }
    if (ended && answer->verb == RUN_VERB_PUBLISH) {
        run_tools_put(text, ", its patch is refused (");
        run_tools_put(text, run_tools_verdict_word(row->verdict));
        run_tools_put(text, ")");
    }
    run_tools_put(text, ": this is not possible now");
}

static bool say_pull_ended(core_buf_t *text, const run_ledger_row *row) {
    if (row == NULL || row->pull_state <= RUN_PULL_OPEN) return false;
    run_tools_put_number(text, "run ", row->run_id, " cannot be continued: its pull request is ");
    run_tools_put(text, row->pull_state == RUN_PULL_MERGED ? "merged" : "closed");
    run_tools_put(text, ", start the issue again if something is left to do");
    return true;
}

static void say_no_repair(core_buf_t *text, const run_answered *answer) {
    run_tools_put_number(text, "run ", answer->run_id, " cannot be continued: it has no patch that can still be published, ");
    run_tools_put(text, "or its patch has changed since you read it; look at the run again");
}

bool run_tools_say_only_one(core_buf_t *text, const char *before, const run_ledger_book *book, uint64_t run_id) {
    const run_ledger_row *other = run_ledger_find(book, run_id);
    if (other == NULL || !run_ledger_works(other) || run_ledger_limit(book) != RUN_RUNS_DEFAULT) return false;
    run_tools_put(text, before);
    run_tools_put_number(text, "only one run at a time is allowed now, and run ", run_id, " is at work");
    return true;
}

static bool say_publish_busy(core_buf_t *text, const run_ledger_row *other) {
    if (other == NULL) return false;
    if (other->phase == RUN_PHASE_PUBLISHING) {
        run_tools_put_number(text, "busy: run ", other->run_id, ", which went on from this one, is publishing");
        return true;
    }
    if (other->parent == 0u) return false;
    run_tools_put_number(text, "busy: run ", other->run_id, ", which went on from this one, is at work; publish is possible when it has ended, or stop it");
    return true;
}

static void say_busy(core_buf_t *text, const run_answered *answer, const run_tools_row_view *known) {
    const run_ledger_book *book = known->book;
    const run_ledger_row *other = run_ledger_find(book, answer->run_id);
    if (answer->verb == RUN_VERB_PUBLISH && say_publish_busy(text, other)) return;
    if (other != NULL && other->issue != answer->issue && run_tools_say_only_one(text, "busy: ", book, answer->run_id)) return;
    run_tools_put_number(text, "busy: run ", answer->run_id, " is working");
    if (other == NULL || run_ledger_limit(book) == RUN_RUNS_DEFAULT) return;
    run_tools_put(text, " on issue ");
    core_buf_put_u64(text, other->issue);
    run_tools_put_project(text, " of project ", known->projects, run_ledger_project(other));
    if (other->issue != answer->issue) run_tools_put(text, ", and no more runs start at once");
}

static void say_wrong_state(core_buf_t *text, const run_answered *answer, const run_ledger_book *book) {
    const run_ledger_row *row = run_ledger_find(book, answer->run_id);
    if (answer->verb == RUN_VERB_RETRY && say_pull_ended(text, row)) return;
    if (answer->verb == RUN_VERB_RETRY && run_ledger_can(row, RUN_VERB_RETRY)) say_no_repair(text, answer);
    else say_state_now(text, answer, book);
}

static void say_no_try(core_buf_t *text, const run_answered *answer) {
    bool gone = answer->answer == RUN_ANSWER_GONE;
    run_tools_put_number(text, gone ? "the patch of run " : "run ", answer->run_id, gone ? " is no longer stored" : " is the third try in a row");
    run_tools_put(text, ", start the issue again");
}

static void say_refused(core_buf_t *text, const run_answered *answer) {
    bool starts = answer->verb == RUN_VERB_START || answer->verb == RUN_VERB_RETRY;
    run_tools_put(text, starts ? "refused: the project of this issue is held or closed, so no new run starts in it"
                               : "refused: a value was not allowed");
}

void run_tools_say_answer(core_buf_t *text, const run_answered *answer, const run_tools_row_view *known) {
    const run_ledger_book *book = known->book;
    if (answer->answer == RUN_ANSWER_TAKEN) say_taken(text, answer);
    else if (answer->answer == RUN_ANSWER_BUSY) say_busy(text, answer, known);
    else if (answer->answer == RUN_ANSWER_UNKNOWN_RUN) run_tools_put(text, "no such run");
    else if (answer->answer == RUN_ANSWER_WRONG_STATE) say_wrong_state(text, answer, book);
    else if (answer->answer == RUN_ANSWER_BAD_ISSUE) run_tools_put(text, "issue must be an integer from 1 to 99999999");
    else if (answer->answer == RUN_ANSWER_BAD_LIMIT) run_tools_put(text, "refused: minutes go from 1 to 60, steps from 1 to 500");
    else if (answer->answer == RUN_ANSWER_TRIES || answer->answer == RUN_ANSWER_GONE) say_no_try(text, answer);
    else say_refused(text, answer);
}
