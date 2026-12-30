#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_say/src/run_say_internal.h"

void run_screen_say_log_title(core_buf_t *into, const run_screen_sight *sight, uint64_t run_id, const run_ledger_row *row) {
    run_words_count(into, "Log of run ", run_id, "");
    if (row == NULL) return;
    run_words_count(into, ", #", row->issue, "");
    run_screen_put_project(into, sight, row);
    run_words_put(into, ": ");
    run_screen_put_other_state(into, row);
}

static bool has_bad_patch(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_READY && row->verdict != RUN_PATCH_GOOD;
}

static bool has_reason(const run_ledger_row *row) {
    return run_ledger_held(row) || row->phase == RUN_PHASE_FAILED || has_bad_patch(row);
}

static void put_reason(core_buf_t *into, const run_ledger_row *row) {
    run_words_put(into, run_ledger_held(row) ? "Nothing is collected: " : "Reason: ");
    if (row->phase == RUN_PHASE_FAILED) {
        run_screen_put_failure(into, row->stage, row->reason);
        return;
    }
    if (has_bad_patch(row)) run_words_verdict(into, row->verdict);
    else run_words_reason(into, row->stage, row->reason);
    run_words_put(into, ".");
}

static bool is_waiting(const run_screen_sight *sight, const run_ledger_row *row) {
    const run_ledger_row *newest = run_screen_row(sight);
    return newest != NULL && newest != row && run_ledger_works(newest);
}

void run_screen_say_log_facts(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    if (row == NULL) {
        run_words_put(into, "This run is no longer listed.");
        return;
    }
    run_screen_put_time(into, sight, row);
    run_words_put(into, ". ");
    run_screen_put_issue(into, sight, row);
    run_words_put(into, ", ");
    run_screen_put_spent(into, row);
    run_words_put(into, ".");
}

bool run_screen_is_reading(const run_screen_sight *sight) {
    const run_view *screen = sight->screen;
    return screen != NULL && screen->next < screen->total && screen->log_count < RUN_OUTPUT_LINES_MAX;
}

void run_screen_put_reading(core_buf_t *into, const run_view *screen) {
    uint64_t lines = screen->log_count + (screen->total - screen->next);
    run_words_count(into, "Reading the log: ", screen->log_count, "");
    run_words_count(into, " of ", lines < RUN_OUTPUT_LINES_MAX ? lines : RUN_OUTPUT_LINES_MAX, " lines");
}

bool run_screen_log_noted(const run_screen_sight *sight, const run_ledger_row *row) {
    return run_screen_is_reading(sight) || is_waiting(sight, row) || (row != NULL && has_reason(row));
}

static void put_sentence(core_buf_t *into, bool *first) {
    if (!*first) core_buf_put_char(into, ' ');
    *first = false;
}

void run_screen_say_log_note(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    bool first = true;
    if (run_screen_is_reading(sight)) {
        put_sentence(into, &first);
        run_screen_put_reading(into, sight->screen);
        core_buf_put_char(into, '.');
    }
    if (row != NULL && has_reason(row)) {
        put_sentence(into, &first);
        put_reason(into, row);
    }
    if (!is_waiting(sight, row)) return;
    put_sentence(into, &first);
    run_words_count(into, "The log of run ", run_screen_row(sight)->run_id, " is not followed while this page is open.");
}
