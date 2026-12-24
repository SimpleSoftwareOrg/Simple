#include <stddef.h>

#include "systems/factory_work/run/run_say/run_say.h"

enum { RUN_SCREEN_EXIT_NO_WAY = 69, RUN_SCREEN_EXIT_HOUR_FULL = 75 };

static const char run_screen_no_way[] = "The agent did not start: its way out does not answer. Run \"mvp.sh start\": it starts only what has stopped, "
                                        "other runs go on. Then press Retry. Discard removes the files of this run.";

static const char run_screen_hour_full[] = "The agent did not start: the hour's requests are used up, try again in an hour. "
                                           "Then press Retry. Discard removes the files of this run.";

static const char run_screen_never[] = "The agent did not start. Retry starts the issue again, Discard removes the files of this run.";

const char *run_screen_not_started(const run_ledger_row *row) {
    if (!run_ledger_never_started(row)) return NULL;
    if (row->cause != RUN_AGENT_CAUSE_EXIT) return run_screen_never;
    if (row->exit_code == RUN_SCREEN_EXIT_NO_WAY) return run_screen_no_way;
    return row->exit_code == RUN_SCREEN_EXIT_HOUR_FULL ? run_screen_hour_full : run_screen_never;
}

const char *run_screen_cut_off_press(const run_ledger_row *row) {
    if (run_ledger_never_started(row)) return "the agent did not start. Retry or discard it";
    return run_ledger_half_done(row) ? "the agent was cut off, so its work may be half done. Retry or discard it" : NULL;
}
