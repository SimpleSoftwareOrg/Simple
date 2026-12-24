#include <stdbool.h>
#include <stddef.h>

#include "systems/factory_work/run/run_say/run_say.h"

enum { RUN_SCREEN_EXIT_NO_WAY = 69, RUN_SCREEN_EXIT_HOUR_FULL = 75 };

static const char run_screen_no_way[] = "The agent did not start: its way out does not answer. Run \"mvp.sh start\": it starts only what has stopped, "
                                        "other runs go on.";

static const char run_screen_hour_full[] = "The agent did not start: the hour's requests are used up, try again in an hour.";

static const char *known_cause(const run_ledger_row *row) {
    if (row->cause != RUN_AGENT_CAUSE_EXIT) return NULL;
    if (row->exit_code == RUN_SCREEN_EXIT_NO_WAY) return run_screen_no_way;
    return row->exit_code == RUN_SCREEN_EXIT_HOUR_FULL ? run_screen_hour_full : NULL;
}

static bool keeps_its_note(const run_ledger_book *ledger, const run_ledger_row *row) {
    return row->parent != 0u && run_ledger_goes_on(ledger, row);
}

bool run_screen_say_not_started(core_buf_t *into, const run_ledger_book *ledger, const run_ledger_row *row) {
    if (!run_ledger_never_started(row)) return false;
    const char *cause = known_cause(row);
    run_words_put(into, cause == NULL ? "The agent did not start." : cause);
    if (keeps_its_note(ledger, row)) {
        run_words_put(into, cause == NULL ? " Try again" : " Then try again");
        run_words_put(into, " with a note; Retry starts the issue from the beginning. ");
    } else {
        run_words_put(into, cause == NULL ? " Retry starts the issue again, " : " Then press Retry. ");
    }
    run_words_put(into, "Discard removes the files of this run.");
    return true;
}

const char *run_screen_cut_off_press(const run_ledger_book *ledger, const run_ledger_row *row) {
    bool goes_on = run_ledger_goes_on(ledger, row);
    if (run_ledger_never_started(row)) {
        return goes_on ? "the agent did not start. Try again with a note, retry or discard it" : "the agent did not start. Retry or discard it";
    }
    if (!run_ledger_half_done(row)) return NULL;
    if (goes_on) return "the agent was cut off, so its work may be half done. Try again with a note, retry or discard it";
    return "the agent was cut off, so its work may be half done. Retry or discard it";
}
