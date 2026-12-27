#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/listing/listing.h"
#include "systems/factory_work/run/run_say/src/run_say_internal.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"
#include "systems/factory_work/run/viewlog/viewlog.h"

enum { RUN_SCREEN_WORD_FIRST = 0x20, RUN_SCREEN_WORD_LAST = 0x7E };

enum { RUN_SCREEN_FILE_PARTS = 3, RUN_SCREEN_DOTS = 3, RUN_SCREEN_LEAD_MASK = 0xc0, RUN_SCREEN_LEAD_INSIDE = 0x80 };

static const char *const run_screen_phases[] = {"", "Preparing", "Running", "Collecting the result", "Ready",
                                                "Publishing", "Published", "Failed", "Discarding", "Discarded"};

static const char *const run_screen_endings[RUN_ENDING_KINDS] = {
    "", "Crashed: the factory was restarted", "Stopped", "Crashed", "Ran out of time", "The model's limit is reached",
    "The agent failed", "Ended without changes", "The patch was refused", "The agent did not start",
};

static const char *const run_screen_unfinished[RUN_ENDING_KINDS] = {
    "", "the agent was cut off", "the agent was stopped", "the agent crashed", "the agent ran out of time",
    "the model's limit is reached", "the agent failed", "", "", "the agent did not start",
};

static const char run_screen_stopped_word[] = "Stopping";

static const char run_screen_again[] = " Retry starts the issue again, Discard removes the files of this run.";

static const char *const run_screen_stages[] = {"the run", "writing the brief", "cloning", "the run", "collecting the result",
                                                "publishing", "discarding"};

static const char run_screen_busy_one[] = "One run is at work. The form and the open issues come back here when it has ended.";
static const char run_screen_busy_two[] = "Two runs are at work. The form and the open issues come back here when one has ended.";

static const char *const run_screen_whys[] = {
    "",
    "",
    "",
    "The agent has ended: its patch is being collected and checked.",
    "",
    "Wait: the pull request is being made.",
    "This run has its pull request. Discard removes its local files only; the pull request and its branch stay.",
    "",
    "Wait: the files of the run are being removed.",
    "The files of the run are gone: only Retry is left.",
};

static const char *const run_screen_pulls[] = {"", " open", " merged", " closed"};

const run_ledger_row *run_screen_row(const run_screen_sight *sight) {
    return sight == NULL ? NULL : run_ledger_newest(sight->ledger);
}

bool run_screen_full(const run_screen_sight *sight) {
    return sight != NULL && run_ledger_working(sight->ledger) >= run_ledger_limit(sight->ledger);
}

uint32_t run_screen_earlier(const run_screen_sight *sight) {
    const run_ledger_row *newest = run_screen_row(sight);
    uint32_t others = newest == NULL ? 0u : sight->ledger->used - 1u;
    if (newest != NULL && run_ledger_second(sight->ledger) != NULL) others--;
    return others < RUN_SCREEN_EARLIER_MAX ? others : RUN_SCREEN_EARLIER_MAX;
}

bool run_screen_stopping(const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row == NULL || sight->screen == NULL || sight->screen->run_id != row->run_id) return false;
    return sight->screen->stopping != 0u && (row->phase == RUN_PHASE_PREPARING || row->phase == RUN_PHASE_RUNNING);
}

static uint64_t tokens_of(const run_ledger_row *row) {
    uint64_t total = 0;
    for (uint32_t index = 0; index < RUN_AGENT_TOKEN_KINDS; index++) {
        uint64_t more = row->tokens[index];
        total = more > UINT64_MAX - total ? UINT64_MAX : total + more;
    }
    return total;
}

static void put_tokens(core_buf_t *into, const run_ledger_row *row) {
    uint64_t cached = row->tokens[RUN_AGENT_TOKEN_CACHED];
    run_words_amount(into, tokens_of(row));
    run_words_put(into, " tokens");
    if (cached == 0u) return;
    run_words_put(into, ", ");
    run_words_amount(into, cached);
    run_words_put(into, " from the cache");
}

static const char *freed_words(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_DISCARDED ? "Discarded after the merge" : "Discarding after the merge";
}

static const char *phase_words(const run_screen_sight *sight, const run_ledger_row *row) {
    uint8_t ending = run_ledger_ending(row);
    if (row->phase > RUN_PHASE_DISCARDED) return "";
    if (ending != RUN_ENDING_NONE) return run_screen_endings[ending];
    if (run_ledger_freed(row)) return freed_words(row);
    return run_screen_stopping(sight) ? run_screen_stopped_word : run_screen_phases[row->phase];
}

const char *run_screen_unfinished_words(const run_ledger_row *row) {
    return run_screen_unfinished[run_ledger_unfinished(row)];
}

static void put_phase(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    uint8_t kind = run_ledger_unfinished(row);
    if (kind == RUN_ENDING_NONE) {
        run_words_put(into, phase_words(sight, row));
        return;
    }
    run_words_put(into, "Not finished: ");
    run_words_put(into, run_screen_unfinished_words(row));
}

void run_screen_put_state(core_buf_t *into, const run_ledger_row *row) {
    put_phase(into, NULL, row);
}

void run_screen_put_other_state(core_buf_t *into, const run_ledger_row *row) {
    bool stopping = row->halt != RUN_HALT_NONE && (row->phase == RUN_PHASE_PREPARING || row->phase == RUN_PHASE_RUNNING);
    if (stopping) run_words_put(into, run_screen_stopped_word);
    else if (run_ledger_works(row)) run_words_put(into, phase_words(NULL, row));
    else run_screen_put_state(into, row);
}

void run_screen_put_time(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    run_words_span(into, run_ledger_seconds(row, sight->screen == NULL ? 0 : sight->screen->now_us));
}

void run_screen_say_other(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    run_words_count(into, "Run ", row->run_id, ", ");
    run_words_count(into, "issue #", row->issue, "");
    run_screen_put_project(into, sight, row);
    run_words_put(into, ": ");
    if (run_ledger_held(row)) {
        run_words_reason(into, row->stage, row->reason);
        return;
    }
    run_screen_put_other_state(into, row);
    run_words_put(into, ", ");
    run_screen_put_time(into, sight, row);
}

void run_screen_say_stop_label(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    run_words_put(into, "Stop");
    if (row == NULL || !run_ledger_works(row) || run_ledger_beside(sight->ledger) == NULL) return;
    run_words_count(into, " run ", row->run_id, "");
}

void run_screen_say_run(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row != NULL) run_words_count(into, "", row->run_id, "");
}

void run_screen_say_phase(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row == NULL) return;
    put_phase(into, sight, row);
}

void run_screen_say_time(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row != NULL) run_screen_put_time(into, sight, row);
}

enum { RUN_SCREEN_LISTED_FULL = LISTING_TITLE_MAX - 3 };

static void put_title(core_buf_t *into, core_str_t title, size_t most) {
    size_t cut = most - RUN_SCREEN_DOTS;
    if (title.len <= most) {
        core_buf_put_str(into, title);
        return;
    }
    while (viewlog_inside(title, cut)) cut--;
    core_buf_put_str(into, (core_str_t){title.ptr, cut});
    run_words_put(into, "...");
}

static void put_named(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row, size_t most) {
    char room[RUN_PUBLISH_TITLE_MAX + 1];
    core_buf_t title;
    if (run_ledger_title(row, run_issues_text(sight->issues)).len == 0u || !core_buf_init(&title, room, sizeof room)) return;
    run_tools_say_title(&title, sight->issues, row);
    run_words_put(into, " ");
    put_title(into, core_buf_str(&title), most);
}

void run_screen_put_issue(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    run_words_count(into, "Issue #", row->issue, "");
    run_screen_put_project(into, sight, row);
    put_named(into, sight, row, RUN_SCREEN_TITLE_MAX);
}

void run_screen_say_facts(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row != NULL) run_screen_put_issue(into, sight, row);
}

void run_screen_put_spent(core_buf_t *into, const run_ledger_row *row) {
    uint8_t ending = run_ledger_ending(row);
    put_tokens(into, row);
    if (run_ledger_ran_out(row)) run_words_count(into, ", the limit of ", row->step_limit, " steps was reached");
    else if (ending != RUN_ENDING_LOST && ending != RUN_ENDING_STOPPED) run_words_agent(into, row->outcome, row->cause);
}

void run_screen_say_spent(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row == NULL) return;
    run_screen_put_spent(into, row);
    if (!run_screen_is_reading(sight)) return;
    run_words_put(into, ". ");
    run_screen_put_reading(into, sight->screen);
}

void run_screen_put_failure(core_buf_t *into, uint8_t at_stage, uint8_t reason) {
    run_words_put(into, at_stage <= RUN_STAGE_DISCARD ? run_screen_stages[at_stage] : run_screen_stages[0]);
    run_words_put(into, " failed: ");
    run_words_reason(into, at_stage, reason);
    run_words_put(into, ".");
}

static void say_stage_failed(core_buf_t *into, uint8_t at_stage, uint8_t reason) {
    run_words_put(into, "Publish is off, ");
    run_screen_put_failure(into, at_stage, reason);
}

static void say_failed(core_buf_t *into, uint8_t at_stage, uint8_t reason) {
    say_stage_failed(into, at_stage, reason);
    run_words_put(into, run_screen_again);
}

static bool fails_again(const run_ledger_row *row) {
    if (row->stage != RUN_STAGE_CLONE) return false;
    return row->reason == RUN_CLONE_WHY_STORE || row->reason == RUN_CLONE_WHY_CONTENT || row->reason == RUN_CLONE_WHY_DIFFERENT;
}

static void say_failed_run(core_buf_t *into, const run_ledger_book *ledger, const run_ledger_row *row) {
    if (row->parent == 0u) {
        say_failed(into, row->stage, row->reason);
        return;
    }
    say_stage_failed(into, row->stage, row->reason);
    run_words_put(into, " Retry starts from scratch, without the note.");
    if (!fails_again(row) && run_ledger_goes_on(ledger, run_ledger_find(ledger, row->parent))) {
        bool key = row->stage == RUN_STAGE_BRIEF && row->reason == RUN_BRIEF_WHY_SECRET;
        run_words_put(into, key ? " To send it again without the key, " : " To send it again, ");
        run_words_count(into, "open the patch of run ", row->parent, ".");
    }
    run_words_put(into, " Discard removes the files of this run.");
}

static void say_no_patch(core_buf_t *into, const run_ledger_row *row) {
    run_words_put(into, "Publish is off: ");
    run_words_verdict(into, row->verdict);
    run_words_put(into, ".");
    run_words_put(into, run_screen_again);
}

bool run_screen_unpublished(const run_ledger_row *row) {
    return run_ledger_can(row, RUN_VERB_PUBLISH) && row->stage == RUN_STAGE_PUBLISH;
}

void run_screen_say_unpublished(core_buf_t *into, const run_ledger_row *row) {
    run_words_put(into, "Publishing failed: ");
    run_words_reason(into, RUN_STAGE_PUBLISH, row->reason);
    run_words_put(into, ".");
}

static void say_ready(core_buf_t *into, const run_ledger_book *ledger, const run_ledger_row *row) {
    if (row->refused == 0u && run_screen_say_not_started(into, ledger, row)) return;
    if (row->verdict != RUN_PATCH_GOOD) {
        say_no_patch(into, row);
        return;
    }
    if (row->refused != 0u) {
        say_failed(into, RUN_STAGE_PUBLISH, row->refused);
        return;
    }
    if (run_ledger_half_done(row)) {
        run_words_put(into, "Publish is off: the agent was cut off, so its work may be half done.");
        run_words_put(into, run_screen_again);
        return;
    }
    if (run_screen_unpublished(row)) run_screen_say_unpublished(into, row);
}

static bool is_undiscarded(const run_ledger_row *row) {
    return row->stage == RUN_STAGE_DISCARD && (row->phase == RUN_PHASE_READY || row->phase == RUN_PHASE_PUBLISHED);
}

static void say_undiscarded(core_buf_t *into, const run_ledger_row *row) {
    if (row == NULL || !is_undiscarded(row)) return;
    run_words_put(into, " Discarding failed: ");
    run_words_reason(into, row->stage, row->reason);
    run_words_put(into, ".");
}

static void say_parent(core_buf_t *into, const run_ledger_row *row) {
    if (row == NULL || row->parent == 0u) return;
    if (core_buf_len(into) > 0u) core_buf_put_char(into, ' ');
    run_words_count(into, "Goes on from run ", row->parent, ".");
}

static void say_unchanged(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    const char *before;
    if (row == NULL) return;
    before = core_buf_str(into).len > 0u ? " " : "";
    if (run_tools_say_unchanged(into, before, sight->ledger, row)) run_words_put(into, ".");
}

void run_screen_say_why(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    uint8_t phase = row == NULL || row->phase > RUN_PHASE_DISCARDED ? RUN_PHASE_FREE : row->phase;
    run_words_put(into, run_screen_whys[phase]);
    if (phase == RUN_PHASE_FAILED) say_failed_run(into, sight->ledger, row);
    if (row != NULL && run_ledger_held(row)) {
        run_words_put(into, run_screen_full(sight) ? " Nothing is collected and nothing new starts: " : " Nothing is collected: ");
        run_words_reason(into, row->stage, row->reason);
        run_words_put(into, ". The factory tries again every 30 seconds.");
    }
    if (phase == RUN_PHASE_READY) say_ready(into, sight->ledger, row);
    say_undiscarded(into, row);
    say_parent(into, row);
    say_unchanged(into, sight, row);
}

uint32_t run_screen_issues_shown(const run_screen_sight *sight) {
    return run_screen_earlier(sight) > 0u ? RUN_SCREEN_ISSUES_FEW : RUN_SCREEN_ISSUES_MAX;
}

static void put_listed(core_buf_t *into, uint32_t count, uint32_t shown) {
    if (count <= shown) {
        run_words_count(into, "Open issues: ", count, " listed.");
        return;
    }
    run_words_count(into, "Open issues: ", shown, " listed, ");
    run_words_count(into, "", (uint64_t)count - shown, " more: type the number to start one.");
}

static void put_age(core_buf_t *into, const run_screen_sight *sight) {
    static const char *const ages[RUN_SCREEN_AGES + 1u] = {
        [RUN_SCREEN_AGE_NOW] = " Read just now.", [RUN_SCREEN_AGE_MINUTE] = " Read over 1 min ago.",
        [RUN_SCREEN_AGE_FIVE] = " Read over 5 min ago.", [RUN_SCREEN_AGE_QUARTER] = " Read over 15 min ago.",
        [RUN_SCREEN_AGE_HOUR] = " Read over 1 h ago.", [RUN_SCREEN_AGES] = ""};
    run_words_put(into, ages[run_screen_age(sight->screen == NULL ? 0 : sight->screen->now_us, sight->issues)]);
}

void run_screen_say_listing(core_buf_t *into, const run_screen_sight *sight) {
    const run_issues_book *book = sight == NULL ? NULL : sight->issues;
    if (book == NULL) return;
    if (run_screen_full(sight)) {
        run_words_put(into, run_ledger_working(sight->ledger) > 1u ? run_screen_busy_two : run_screen_busy_one);
        return;
    }
    if (run_screen_row(sight) == NULL) run_words_put(into, "No run yet: choose an issue and press Start. ");
    if (book->asking != 0u) {
        run_words_put(into, "Reading the open issues.");
        return;
    }
    if (book->reason != 0u) {
        run_words_put(into, "The open issues could not be read: ");
        run_words_reason(into, RUN_STAGE_NONE, book->reason);
        run_words_put(into, ". ");
    }
    put_listed(into, book->count, run_screen_issues_shown(sight));
    put_age(into, sight);
}

static bool has_result(const run_ledger_row *row) {
    if (row == NULL) return false;
    if (row->phase >= RUN_PHASE_READY && row->phase <= RUN_PHASE_PUBLISHED) return true;
    return row->files != 0u;
}

void run_screen_say_result(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (!has_result(row)) return;
    if (row->verdict == RUN_PATCH_EMPTY) {
        run_words_put(into, row->has_report != 0u ? "No files changed, with a report" : "No files changed, without a report");
        return;
    }
    run_words_count(into, "", row->files, row->files == 1u ? " file, +" : " files, +");
    core_buf_put_u64(into, row->added);
    run_words_count(into, " -", row->removed, ", patch ");
    if (run_ledger_has_patch(row)) {
        run_tools_put_hash(into, row->patch);
        run_words_put(into, " ");
    }
    run_words_put(into, row->verdict == RUN_PATCH_GOOD ? "check passed" : "check failed");
    run_words_put(into, row->has_report != 0u ? ", with a report" : ", without a report");
    if (row->has_report == 0u || !run_ledger_has_patch(row)) return;
    run_words_put(into, ". ");
    run_tools_say_answers(into, row);
}

static void put_checks(core_buf_t *into, const run_ledger_row *row) {
    if (row->total == 0u) return;
    run_words_count(into, ", ", row->passed, " of ");
    run_words_count(into, "", row->total, " checks passed");
    if (row->failed != 0u) run_words_count(into, ", ", row->failed, " failed");
}

void run_screen_say_pull(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    if (row == NULL || row->pull == 0u) return;
    run_words_count(into, "Pull request #", row->pull, row->pull_state <= RUN_PULL_CLOSED ? run_screen_pulls[row->pull_state] : "");
    if (run_ledger_conflicts(row)) run_words_put(into, ", conflicts with main");
    put_checks(into, row);
    run_screen_put_site(into, sight, row);
}

static bool is_plain(unsigned char letter) {
    return letter >= RUN_SCREEN_WORD_FIRST && letter <= RUN_SCREEN_WORD_LAST;
}

static void put_plain(core_buf_t *into, core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    for (size_t index = 0; index < text.len; index++) {
        if (is_plain(bytes[index])) core_buf_put(into, &bytes[index], 1u);
        else run_words_put(into, "?");
    }
}

void run_screen_put_path(core_buf_t *into, core_str_t path) {
    size_t cut = path.len > RUN_SCREEN_PATH_MAX ? path.len - (RUN_SCREEN_PATH_MAX - RUN_SCREEN_DOTS) : 0u;
    if (cut != 0u) run_words_put(into, "...");
    put_plain(into, (core_str_t){path.ptr + cut, path.len - cut});
}

void run_screen_say_title(core_buf_t *into, core_str_t title) {
    core_buf_put_str(into, title);
    if (title.len >= RUN_SCREEN_LISTED_FULL) run_words_put(into, "...");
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
    run_words_put(into, " +");
    put_plain(into, parts[1]);
    run_words_put(into, " -");
    put_plain(into, parts[2]);
    run_words_put(into, " ");
    run_screen_put_path(into, rest);
}

static void put_short(core_buf_t *into, const run_ledger_row *row) {
    const char *why = NULL;
    if (row->phase == RUN_PHASE_FAILED) why = run_tools_reason_word(row->stage, row->reason);
    if (run_ledger_ending(row) == RUN_ENDING_REFUSED) why = run_tools_verdict_word(row->verdict);
    if (why != NULL) {
        run_words_put(into, ": ");
        run_words_put(into, why);
    }
    if (is_undiscarded(row)) run_words_put(into, ", discard failed");
}

static void put_follower(core_buf_t *into, const run_ledger_book *ledger, const run_ledger_row *row) {
    const run_ledger_row *published = run_ledger_published_after(ledger, row->run_id);
    const run_ledger_row *publishing = run_ledger_publishing_after(ledger, row->run_id);
    const run_ledger_row *working = run_ledger_working_after(ledger, row->run_id);
    const run_ledger_row *follower = published != NULL ? published : publishing;
    if (follower == NULL) follower = working;
    if (follower == NULL) follower = run_ledger_follower(ledger, row->run_id);
    if (follower == NULL) return;
    run_words_count(into, ", run ", follower->run_id, " went on from this one");
    if (published != NULL) run_words_put(into, " and is published");
    else if (publishing != NULL) run_words_put(into, " and is publishing");
    else if (working != NULL) run_words_put(into, " and is at work");
}

void run_screen_say_earlier(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    run_words_count(into, "#", row->issue, "");
    run_screen_put_project(into, sight, row);
    put_named(into, sight, row, RUN_SCREEN_TITLE_FEW);
    run_words_put(into, ", ");
    run_screen_put_state(into, row);
    put_short(into, row);
    put_follower(into, sight->ledger, row);
    if (row->pull != 0u) {
        run_words_count(into, ", pull request #", row->pull, "");
        run_screen_put_home(into, sight, row);
        return;
    }
    if (row->files == 0u) return;
    run_words_count(into, ", ", row->files, row->files == 1u ? " file, +" : " files, +");
    core_buf_put_u64(into, row->added);
    run_words_count(into, " -", row->removed, "");
}
