#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

void icash_sync_absent_track(icash_sync_sync *sync, const icash_queued *queued) {
    if (queued->listing != ICASH_LISTING_OPEN) return;
    for (uint32_t index = 0; index < queued->count && index < ICASH_LISTED_IDS; index++) {
        uint32_t receipt = queued->ids[index];
        if (receipt != 0 && icash_sync_is_queued(sync, receipt)) icash_absent_track(&sync->absent, receipt);
    }
}

void icash_sync_absent_seen(icash_sync_sync *sync, const icash_listed *listed) {
    for (uint32_t index = 0; index < listed->count && index < ICASH_LISTED_IDS; index++) {
        icash_absent_drop(&sync->absent, listed->ids[index]);
    }
}

bool icash_sync_absent_answer(const icash_done *done) {
    bool kept = done->status == 0 || done->status == MONEY_RECEIPT_OPEN;
    return kept && done->skipped > 0 && (done->flags & ICASH_SYNC_NO_SUCH_RECEIPT) != 0;
}

static bool gives_up(const icash_done *done) {
    return done->status == MONEY_RECEIPT_OPEN && icash_sync_absent_answer(done);
}

static void settle_fetched(icash_sync_sync *sync, uint32_t receipt) {
    for (uint32_t index = 0; index < ICASH_SYNC_FETCHED_CAP; index++) {
        if (sync->fetched[index].receipt == receipt) sync->fetched[index].status = MONEY_RECEIPT_VOID;
    }
}

void icash_sync_absent_answered(icash_sync_sync *sync, const icash_done *done, int64_t seconds) {
    uint32_t receipt = sync->arg.item_id;
    if (icash_absent_of(&sync->absent, receipt) == NULL) return;
    if (icash_sync_absent_answer(done)) {
        icash_absent_note(&sync->absent, receipt, seconds);
        if (!gives_up(done)) return;
        icash_absent_give_up(&sync->absent, receipt);
        settle_fetched(sync, receipt);
        return;
    }
    if (done->status == MONEY_RECEIPT_VOID && done->skipped > 0) settle_fetched(sync, receipt);
    icash_absent_drop(&sync->absent, receipt);
}

bool icash_sync_gone_now(const icash_sync_sync *sync, const outcall_done *done, int64_t seconds) {
    icash_done result;
    if (sync->operation != ICASH_OP_RECEIPT || icash_sync_outcome_of(done->outcome) != OUTCALL_OUTCOME_OK) return false;
    memcpy(&result, done->done_arg, sizeof result);
    if (result.answer == ICASH_ANSWER_LOGGED_IN || result.answer == ICASH_ANSWER_SESSION_LOST) return false;
    if (result.answer == ICASH_ANSWER_SORT_REFUSED || result.answer == ICASH_ANSWER_CHANGE_REFUSED) return false;
    return result.status == 0 && icash_sync_absent_answer(&result) && icash_absent_due(&sync->absent, sync->arg.item_id, seconds);
}
