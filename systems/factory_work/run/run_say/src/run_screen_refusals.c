#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_say/run_say.h"

static const char *const run_screen_verbs[] = {"", "Start", "Stop", "Publish", "Discard", "Retry", "Reload issues"};

static const char *const run_screen_answers[] = {
    "", "", "another run is going", "that run is not in the list", "that run is not in a state for it any more",
    "the issue number must have 1 to 8 digits", "a value was not allowed",
    "minutes go from 1 to 60 and steps from 1 to 500", "the patch was only just opened, or a part of it was not. Look at it and press again",
};

static const char *reason_of(const run_view *screen, const run_ledger_book *ledger) {
    bool pressed = screen->answer == RUN_ANSWER_WRONG_STATE && screen->verb == RUN_VERB_PUBLISH;
    if (pressed && run_ledger_half_done(run_ledger_find(ledger, screen->refused_run))) {
        return "the agent was cut off, so its work may be half done. Retry or discard it";
    }
    if (screen->answer != RUN_ANSWER_UNREAD || screen->verb == RUN_VERB_PUBLISH) return run_screen_answers[screen->answer];
    const run_ledger_row *row = run_ledger_find(ledger, screen->refused_run);
    if (screen->verb == RUN_VERB_DISCARD && run_ledger_half_done(row)) {
        return "its patch was only just opened, or is not open. Look at it and press again";
    }
    if (screen->verb == RUN_VERB_DISCARD && run_ledger_worth_a_look(row)) {
        return "its patch can still be published and was only just opened, or is not open. Look at it and press again";
    }
    return "the page had just changed. Press again";
}

static const run_ledger_row *held_in_the_way(const run_screen_sight *sight) {
    const run_ledger_row *same = run_ledger_working_on(sight->ledger, sight->screen->refused_issue);
    const run_ledger_row *newest = run_screen_row(sight);
    if (same == NULL && !run_screen_full(sight)) return NULL;
    for (uint32_t index = 0; index < sight->ledger->used; index++) {
        const run_ledger_row *row = &sight->ledger->rows[index];
        if (row != newest && run_ledger_held(row) && (same == NULL || same == row)) return row;
    }
    return NULL;
}

static bool say_busy(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight->screen;
    if (screen->answer != RUN_ANSWER_BUSY) return false;
    const run_ledger_row *held = held_in_the_way(sight);
    if (held != NULL) {
        run_words_count(into, "run ", held->run_id, "'s container is stuck");
        return true;
    }
    if (run_ledger_working_on(sight->ledger, screen->refused_issue) != NULL) {
        run_words_count(into, "issue #", screen->refused_issue, " is being worked on already");
    } else if (run_ledger_working(sight->ledger) >= RUN_RUNS_MAX) {
        run_words_put(into, "two runs are going");
    } else {
        run_words_put(into, reason_of(screen, sight->ledger));
    }
    return true;
}

static void say_refusal(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight->screen;
    if (screen->verb == RUN_VERB_STOP && screen->answer == RUN_ANSWER_WRONG_STATE) {
        run_words_put(into, "that run can no longer be stopped");
        return;
    }
    if (say_busy(into, sight)) return;
    run_words_put(into, reason_of(screen, sight->ledger));
}

void run_screen_say_answer(core_buf_t *into, const run_screen_sight *sight) {
    const run_view *screen = sight == NULL ? NULL : sight->screen;
    if (screen == NULL || screen->answer <= RUN_ANSWER_TAKEN || screen->answer > RUN_ANSWER_UNREAD) return;
    if (screen->verb == 0u || screen->verb > RUN_VERB_ISSUES) return;
    run_words_put(into, run_screen_verbs[screen->verb]);
    run_words_put(into, " was refused: ");
    say_refusal(into, sight);
    run_words_put(into, ".");
}
