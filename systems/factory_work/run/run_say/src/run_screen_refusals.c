#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

static const char *const run_screen_verbs[] = {"", "Start", "Stop", "Publish", "Discard", "Retry", "Reload issues"};

static const char *const run_screen_answers[] = {
    "", "", "another run is going", "that run is not in the list", "that run is not in a state for it any more",
    "the issue number must have 1 to 8 digits", "a value was not allowed",
    "minutes go from 1 to 60 and steps from 1 to 500", "the patch was only just opened, or a part of it was not. Look at it and press again",
    "this is the third try in a row. Start the issue again", "its patch is no longer stored. Start the issue again",
};

_Static_assert(sizeof run_screen_answers / sizeof run_screen_answers[0] == RUN_ANSWER_GONE + 1u, "every answer has its words");

bool run_screen_says_again(const run_screen_sight *sight) {
    return sight != NULL && sight->screen != NULL && sight->screen->again == RUN_SCREEN_AGAIN_ANSWERED && sight->screen->verb == RUN_VERB_RETRY;
}

static const char *no_patch_words(const run_ledger_row *row) {
    if (row != NULL && row->pull_state == RUN_PULL_MERGED) return "its pull request is merged";
    if (row != NULL && row->pull_state == RUN_PULL_CLOSED) return "its pull request is closed";
    return "it has no good patch to go on from, or it has changed. Look at the run again";
}

static bool say_again(core_buf_t *into, const run_screen_sight *sight) {
    if (!run_screen_says_again(sight) || sight->screen->answer != RUN_ANSWER_WRONG_STATE) return false;
    run_words_put(into, no_patch_words(run_ledger_find(sight->ledger, sight->screen->refused_run)));
    return true;
}

static const char run_screen_held[] = "the project of this issue is held or closed, so no new run starts in it";
static const char run_screen_held_note[] = "the note shows nothing, or the project of this issue is held or closed";

static const char *unread_discard(const run_ledger_row *row) {
    if (run_ledger_half_done(row)) return "its patch was only just opened, or is not open. Look at it and press again";
    return "its patch can still be published and was only just opened, or is not open. Look at it and press again";
}

static const char *held_words(const run_view *screen) {
    if (screen->answer != RUN_ANSWER_REFUSED) return NULL;
    if (screen->verb != RUN_VERB_START && screen->verb != RUN_VERB_RETRY) return NULL;
    return screen->again == RUN_SCREEN_AGAIN_ANSWERED ? run_screen_held_note : run_screen_held;
}

static const char *reason_of(const run_view *screen, const run_ledger_book *ledger) {
    const run_ledger_row *row = run_ledger_find(ledger, screen->refused_run);
    bool pressed = screen->answer == RUN_ANSWER_WRONG_STATE && screen->verb == RUN_VERB_PUBLISH;
    const char *cut_off = pressed ? run_screen_cut_off_press(ledger, row) : NULL;
    const char *held = held_words(screen);
    if (cut_off != NULL) return cut_off;
    if (held != NULL) return held;
    if (screen->answer != RUN_ANSWER_UNREAD || screen->verb == RUN_VERB_PUBLISH) return run_screen_answers[screen->answer];
    if (screen->verb == RUN_VERB_DISCARD && run_ledger_worth_a_look(row)) return unread_discard(row);
    return "the page had just changed. Press again";
}

static const run_ledger_row *same_issue(const run_screen_sight *sight) {
    const run_view *screen = sight->screen;
    const run_ledger_row *tried = screen->verb == RUN_VERB_RETRY ? run_ledger_find(sight->ledger, screen->again_run) : NULL;
    uint32_t project = tried == NULL ? RUN_PROJECT_FIRST : run_ledger_project(tried);
    return run_ledger_working_on(sight->ledger, project, screen->refused_issue);
}

static const run_ledger_row *held_in_the_way(const run_screen_sight *sight) {
    const run_ledger_row *same = same_issue(sight);
    const run_ledger_row *newest = run_screen_row(sight);
    if (same == NULL && !run_screen_full(sight)) return NULL;
    for (uint32_t index = 0; index < sight->ledger->used; index++) {
        const run_ledger_row *row = &sight->ledger->rows[index];
        if (row != newest && run_ledger_held(row) && (same == NULL || same == row)) return row;
    }
    return NULL;
}

static void say_issue_busy(core_buf_t *into, const run_screen_sight *sight) {
    static const char *const going[RUN_RUNS_MAX + 1] = {"", "", "two runs are going", "three runs are going", "four runs are going"};
    const run_ledger_row *held = held_in_the_way(sight);
    const run_ledger_row *same = same_issue(sight);
    if (held != NULL) run_words_count(into, "run ", held->run_id, "'s container is stuck");
    else if (same != NULL) {
        run_words_count(into, "issue #", same->issue, "");
        run_screen_put_project(into, sight, same);
        run_words_put(into, " is being worked on already");
    } else if (run_ledger_working(sight->ledger) > 1u && run_screen_full(sight)) {
        uint32_t working = run_ledger_working(sight->ledger);
        run_words_put(into, going[working < RUN_RUNS_MAX ? working : RUN_RUNS_MAX]);
    } else if (!run_tools_say_only_one(into, "", sight->ledger, sight->screen->refused_run)) {
        run_words_put(into, reason_of(sight->screen, sight->ledger));
    }
}

static bool say_busy(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight->screen;
    if (screen->answer != RUN_ANSWER_BUSY) return false;
    const run_ledger_row *other = run_ledger_find(sight->ledger, screen->refused_run);
    if (screen->verb == RUN_VERB_PUBLISH && other != NULL && other->phase == RUN_PHASE_PUBLISHING) {
        run_words_count(into, "run ", screen->refused_run, ", which went on from it, is publishing");
    } else if (screen->verb == RUN_VERB_PUBLISH) {
        run_words_count(into, "run ", screen->refused_run, " is continuing this patch. Wait for it, or stop it first");
    } else {
        say_issue_busy(into, sight);
    }
    return true;
}

static bool say_published_after(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight->screen;
    if (screen->verb != RUN_VERB_PUBLISH || screen->answer != RUN_ANSWER_WRONG_STATE) return false;
    const run_ledger_row *later = run_ledger_published_after(sight->ledger, screen->refused_run);
    if (later == NULL) return false;
    run_words_count(into, "run ", later->run_id, ", which went on from it, is published");
    return true;
}

static void say_refusal(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight->screen;
    if (screen->verb == RUN_VERB_STOP && screen->answer == RUN_ANSWER_WRONG_STATE) {
        run_words_put(into, "that run can no longer be stopped");
        return;
    }
    if (say_again(into, sight) || say_busy(into, sight) || say_published_after(into, sight)) return;
    run_words_put(into, reason_of(screen, sight->ledger));
}

void run_screen_say_answer(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight == NULL ? NULL : sight->screen;
    if (screen == NULL || screen->answer <= RUN_ANSWER_TAKEN || screen->answer > RUN_ANSWER_GONE) return;
    if (screen->verb == 0u || screen->verb > RUN_VERB_ISSUES) return;
    if (run_screen_says_again(sight)) run_words_count(into, "Trying again from run ", screen->again_run, "");
    else run_words_put(into, run_screen_verbs[screen->verb]);
    run_words_put(into, " was refused: ");
    say_refusal(into, sight);
    run_words_put(into, ".");
}

static const char run_screen_busy_one[] = "One run is at work. The form and the open issues come back here when it has ended.";
static const char run_screen_busy_more[] = " runs are at work. The form and the open issues come back here when one has ended.";
static const char *const run_screen_counts[RUN_RUNS_MAX + 1] = {"No", "One", "Two", "Three", "Four"};

void run_say_busy(core_buf_t *into, uint32_t working) {
    if (working > 1u && working <= RUN_RUNS_MAX) run_words_put(into, run_screen_counts[working]);
    run_words_put(into, working > 1u ? run_screen_busy_more : run_screen_busy_one);
}
