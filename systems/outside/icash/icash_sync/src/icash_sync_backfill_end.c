#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static void set_pace(icash_sync_backfill *backfill, uint32_t seconds) {
    backfill->pace_s = seconds;
    backfill->pace_fresh = 1;
}

static void page_ok(icash_sync_sync *sync, const icash_done *done) {
    icash_sync_backfill *backfill = &sync->backfill;
    backfill->attempts = 0;
    if ((done->flags & ICASH_DONE_END) != 0 || done->rows == 0) {
        backfill->listing = 0;
        return;
    }
    backfill->offset = icash_sync_add(backfill->offset, done->rows);
}

static void lines_ok(icash_sync_sync *sync) {
    icash_sync_backfill_pop(&sync->backfill);
    sync->backfill.fetched = icash_sync_add(sync->backfill.fetched, 1);
}

static void count_attempt(icash_sync_sync *sync) {
    icash_sync_backfill *backfill = &sync->backfill;
    backfill->attempts = icash_sync_up(backfill->attempts);
    if (backfill->attempts < ICASH_SYNC_HEAD_ATTEMPTS_MAX) return;
    backfill->attempts = 0;
    if (sync->operation == ICASH_OP_BACKFILL) {
        backfill->listing = 0;
        return;
    }
    icash_sync_backfill_pop(backfill);
    backfill->dropped = icash_sync_add(backfill->dropped, 1);
}

static void failed(icash_sync_sync *sync, uint8_t outcome, bool current) {
    icash_sync_backfill *backfill = &sync->backfill;
    backfill->streak = icash_wait_streak(backfill->streak);
    set_pace(backfill, icash_wait_doubled(ICASH_SYNC_RETRY_BASE_S, backfill->streak, ICASH_SYNC_RETRY_CAP_S));
    if (current && icash_sync_unreadable(outcome)) count_attempt(sync);
}

static uint32_t limited_wait(uint16_t retry_after_s) {
    if (retry_after_s == 0) return ICASH_SYNC_BACKFILL_LIMITED_S;
    return retry_after_s < ICASH_SYNC_RETRY_AFTER_MAX_S ? retry_after_s : (uint32_t)ICASH_SYNC_RETRY_AFTER_MAX_S;
}

static void succeeded(icash_sync_sync *sync, const icash_done *done, bool current) {
    sync->backfill.streak = 0;
    if (!current) return;
    if (sync->operation == ICASH_OP_LINES) lines_ok(sync);
    else page_ok(sync, done);
}

static bool relogin(const icash_done *done) {
    return done->answer == ICASH_ANSWER_LOGGED_IN || done->answer == ICASH_ANSWER_SESSION_LOST;
}

void icash_sync_backfill_end(icash_sync_sync *sync, const icash_ended *ended, const icash_done *done) {
    uint8_t outcome = icash_sync_outcome_of(ended->outcome);
    bool current = icash_sync_backfill_current(sync);
    if (ended->note == ICASH_NOTE_NOT_CONFIGURED) set_pace(&sync->backfill, ICASH_SYNC_CONFIG_RETRY_S);
    else if (relogin(done) && (done->flags & ICASH_DONE_LOGIN_ASKED) != 0) return;
    else if (relogin(done)) failed(sync, outcome, false);
    else if (outcome == OUTCALL_OUTCOME_OK) succeeded(sync, done, current);
    else if (outcome == OUTCALL_OUTCOME_LIMITED) set_pace(&sync->backfill, limited_wait(ended->retry_after_s));
    else failed(sync, outcome, current);
}
