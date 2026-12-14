#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static bool relogin(const icash_done *done) {
    return done->answer == ICASH_ANSWER_LOGGED_IN || done->answer == ICASH_ANSWER_SESSION_LOST;
}

static void succeeded(icash_sync_sync *sync, const icash_done *done, bool current) {
    sync->backfill.streak = 0;
    if (!current) return;
    if (sync->operation == ICASH_OP_LINES) icash_backfill_lines_done(&sync->backfill);
    else icash_backfill_page_done(&sync->backfill, (done->flags & ICASH_DONE_END) != 0, done->rows);
}

static void failed(icash_sync_sync *sync, uint8_t outcome, bool current) {
    icash_backfill_failed(&sync->backfill);
    if (current && icash_sync_unreadable(outcome)) {
        icash_backfill_unreadable(&sync->backfill, sync->operation == ICASH_OP_BACKFILL);
    }
}

void icash_sync_backfill_end(icash_sync_sync *sync, const icash_ended *ended, const icash_done *done) {
    uint8_t outcome = icash_sync_outcome_of(ended->outcome);
    bool current = icash_sync_backfill_current(sync);
    if (ended->note == ICASH_NOTE_NOT_CONFIGURED) icash_backfill_wait(&sync->backfill, ICASH_SYNC_CONFIG_RETRY_S);
    else if (relogin(done) && (done->flags & ICASH_DONE_LOGIN_ASKED) != 0) return;
    else if (relogin(done)) failed(sync, outcome, false);
    else if (outcome == OUTCALL_OUTCOME_OK) succeeded(sync, done, current);
    else if (outcome == OUTCALL_OUTCOME_LIMITED) icash_backfill_limited(&sync->backfill, ended->retry_after_s);
    else failed(sync, outcome, current);
}
