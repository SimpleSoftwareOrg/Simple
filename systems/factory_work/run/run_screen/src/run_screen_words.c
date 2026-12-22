#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

enum { RUN_SCREEN_WORD_FIRST = 0x20, RUN_SCREEN_WORD_LAST = 0x7E, RUN_SCREEN_FILE_PARTS = 3 };

static const char *const run_screen_phases[] = {"idle", "preparing", "running", "collecting the result", "ready",
                                                "publishing", "published", "failed", "discarding", "discarded"};

static const char *const run_screen_stages[] = {"the run", "writing the brief", "cloning", "the run", "collecting the result",
                                                "publishing", "discarding"};

static const char *const run_screen_verbs[] = {"", "Start", "Stop", "Publish", "Discard", "Retry", "Reload issues"};

static const char *const run_screen_answers[] = {
    "", "", "another run is going", "there is no such run", "the run is not in a state for it",
    "the issue number must have 1 to 8 digits", "a value was not allowed",
};

static const char *const run_screen_whys[] = {
    "No run yet: choose an issue and press Start.",
    "Publish, Discard and Retry come when the run has ended.",
    "Publish, Discard and Retry come when the run has ended.",
    "The agent has ended: its patch is being collected and checked.",
    "",
    "Wait: the pull request is being made.",
    "Publish is done: this run has its pull request.",
    "",
    "Wait: the files of the run are being removed.",
    "The files of the run are gone: only Retry is left.",
};

static const char *const run_screen_pulls[] = {"", " open", " merged", " closed"};

const run_ledger_row *run_screen_row(const run_screen_sight *sight) {
    return sight == NULL ? NULL : run_ledger_newest(sight->ledger);
}

bool run_screen_stopping(const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row == NULL || sight->screen == NULL || sight->screen->run_id != row->run_id) return false;
    return sight->screen->stopping != 0u && (row->phase == RUN_PHASE_PREPARING || row->phase == RUN_PHASE_RUNNING);
}

static void put_count(core_buf_t *into, const char *before, uint64_t count, const char *after) {
    run_screen_put_word(into, before);
    core_buf_put_u64(into, count);
    run_screen_put_word(into, after);
}

static uint64_t tokens_of(const run_ledger_row *row) {
    uint64_t total = 0;
    for (uint32_t index = 0; index < RUN_AGENT_TOKEN_KINDS; index++) {
        uint64_t more = row->tokens[index];
        total = more > UINT64_MAX - total ? UINT64_MAX : total + more;
    }
    return total;
}

void run_screen_say_status(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    int64_t now_us = row == NULL || sight->screen == NULL ? 0 : sight->screen->now_us;
    if (row == NULL || row->phase > RUN_PHASE_DISCARDED) {
        run_screen_put_word(into, run_screen_phases[RUN_PHASE_FREE]);
        return;
    }
    run_screen_put_word(into, run_screen_stopping(sight) ? "stopping" : run_screen_phases[row->phase]);
    put_count(into, ", issue #", row->issue, "");
    put_count(into, ", ", run_ledger_seconds(row, now_us), " s");
    put_count(into, ", ", tokens_of(row), " tokens");
    run_screen_put_agent(into, row);
}

static void say_failed(core_buf_t *into, const run_ledger_row *row) {
    const char *stage = row->stage <= RUN_STAGE_DISCARD ? run_screen_stages[row->stage] : run_screen_stages[0];
    run_screen_put_word(into, "Publish is off, ");
    run_screen_put_word(into, stage);
    run_screen_put_word(into, " failed: ");
    run_screen_put_reason(into, row->stage, row->reason);
    run_screen_put_word(into, ".");
}

static void say_ready(core_buf_t *into, const run_ledger_row *row) {
    if (row->verdict != RUN_PATCH_GOOD) {
        run_screen_put_word(into, "Publish is off: ");
        run_screen_put_verdict(into, row->verdict);
        run_screen_put_word(into, ".");
        return;
    }
    if (row->stage != RUN_STAGE_PUBLISH) return;
    run_screen_put_word(into, "Publishing failed: ");
    run_screen_put_reason(into, row->stage, row->reason);
    run_screen_put_word(into, ".");
}

void run_screen_say_why(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    uint8_t phase = row == NULL || row->phase > RUN_PHASE_DISCARDED ? RUN_PHASE_FREE : row->phase;
    run_screen_put_word(into, run_screen_whys[phase]);
    if (phase == RUN_PHASE_FAILED) say_failed(into, row);
    if (phase == RUN_PHASE_READY) say_ready(into, row);
    if (phase != RUN_PHASE_PREPARING || run_ledger_can(row, RUN_VERB_STOP)) return;
    run_screen_put_word(into, " Stop works once the repository is cloned.");
}

void run_screen_say_answer(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight == NULL ? NULL : sight->screen;
    if (screen == NULL || screen->answer <= RUN_ANSWER_TAKEN || screen->answer > RUN_ANSWER_REFUSED) return;
    if (screen->verb == 0u || screen->verb > RUN_VERB_ISSUES) return;
    run_screen_put_word(into, run_screen_verbs[screen->verb]);
    run_screen_put_word(into, " was refused: ");
    run_screen_put_word(into, run_screen_answers[screen->answer]);
    run_screen_put_word(into, ".");
}

void run_screen_say_listing(core_buf_t *into, const run_screen_sight *sight) {
    const run_issues_book *book = sight == NULL ? NULL : sight->issues;
    if (book == NULL) return;
    if (book->asking != 0u) {
        run_screen_put_word(into, "Reading the open issues.");
        return;
    }
    if (book->reason != 0u) {
        run_screen_put_word(into, "The open issues could not be read: ");
        run_screen_put_reason(into, RUN_STAGE_NONE, book->reason);
        run_screen_put_word(into, ". ");
    }
    put_count(into, "Open issues listed: ", book->count, ".");
}

static bool has_result(const run_ledger_row *row) {
    if (row == NULL) return false;
    if (row->phase >= RUN_PHASE_READY && row->phase <= RUN_PHASE_PUBLISHED) return true;
    return row->files != 0u;
}

void run_screen_say_result(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (!has_result(row)) return;
    put_count(into, "", row->files, " files, +");
    core_buf_put_u64(into, row->added);
    put_count(into, " -", row->removed, ", ");
    run_screen_put_verdict(into, row->verdict);
}

void run_screen_say_report(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (!has_result(row)) return;
    run_screen_put_word(into, row->has_report != 0u ? "The agent wrote a report." : "The agent wrote no report.");
}

void run_screen_say_pull(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row == NULL || row->pull == 0u) return;
    put_count(into, "#", row->pull, row->pull_state <= RUN_PULL_CLOSED ? run_screen_pulls[row->pull_state] : "");
    if (row->total == 0u) return;
    put_count(into, ", ", row->passed, " of ");
    put_count(into, "", row->total, " passed");
    if (row->failed != 0u) put_count(into, ", ", row->failed, " failed");
}

static bool is_plain(unsigned char letter) {
    return letter >= RUN_SCREEN_WORD_FIRST && letter <= RUN_SCREEN_WORD_LAST;
}

static void put_plain(core_buf_t *into, core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    for (size_t index = 0; index < text.len; index++) {
        if (is_plain(bytes[index])) core_buf_put(into, &bytes[index], 1u);
        else run_screen_put_word(into, "?");
    }
}

void run_screen_say_file(core_buf_t *into, core_str_t row) {
    core_str_t space = core_str_from_cstr(" ");
    core_str_t rest = row;
    core_str_t parts[RUN_SCREEN_FILE_PARTS];
    for (uint32_t index = 0; index < RUN_SCREEN_FILE_PARTS; index++) {
        if (core_str_split_once(rest, space, &parts[index], &rest)) continue;
        put_plain(into, row);
        return;
    }
    put_plain(into, parts[0]);
    run_screen_put_word(into, " +");
    put_plain(into, parts[1]);
    run_screen_put_word(into, " -");
    put_plain(into, parts[2]);
    run_screen_put_word(into, " ");
    put_plain(into, rest);
}
