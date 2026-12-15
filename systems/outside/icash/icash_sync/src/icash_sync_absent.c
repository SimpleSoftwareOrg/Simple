#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static uint32_t place_of(const icash_sync_sync *sync, uint32_t receipt) {
    uint32_t place = 0;
    while (place < ICASH_SYNC_ABSENT_CAP && sync->absent[place].receipt != receipt) place++;
    return place;
}

const icash_sync_absent *icash_sync_absent_of(const icash_sync_sync *sync, uint32_t receipt) {
    uint32_t place = sync == NULL || receipt == 0 ? ICASH_SYNC_ABSENT_CAP : place_of(sync, receipt);
    return place < ICASH_SYNC_ABSENT_CAP ? &sync->absent[place] : NULL;
}

static icash_sync_absent *row_of(icash_sync_sync *sync, uint32_t receipt) {
    uint32_t place = receipt == 0 ? ICASH_SYNC_ABSENT_CAP : place_of(sync, receipt);
    return place < ICASH_SYNC_ABSENT_CAP ? &sync->absent[place] : NULL;
}

static void track(icash_sync_sync *sync, uint32_t receipt) {
    uint32_t place = place_of(sync, 0);
    if (receipt == 0 || row_of(sync, receipt) != NULL || !icash_sync_is_queued(sync, receipt)) return;
    if (place >= ICASH_SYNC_ABSENT_CAP) {
        place = sync->absent_next % ICASH_SYNC_ABSENT_CAP;
        sync->absent_next = (place + 1u) % ICASH_SYNC_ABSENT_CAP;
    }
    memset(&sync->absent[place], 0, sizeof sync->absent[place]);
    sync->absent[place].receipt = receipt;
}

void icash_sync_absent_track(icash_sync_sync *sync, const icash_queued *queued) {
    if (queued->listing != ICASH_LISTING_OPEN) return;
    for (uint32_t index = 0; index < queued->count && index < ICASH_LISTED_IDS; index++) track(sync, queued->ids[index]);
}

static void drop(icash_sync_sync *sync, uint32_t receipt) {
    icash_sync_absent *row = row_of(sync, receipt);
    if (row != NULL) memset(row, 0, sizeof *row);
}

void icash_sync_absent_seen(icash_sync_sync *sync, const icash_listed *listed) {
    for (uint32_t index = 0; index < listed->count && index < ICASH_LISTED_IDS; index++) drop(sync, listed->ids[index]);
}

void icash_sync_absent_clear(icash_sync_sync *sync, uint32_t receipt) {
    icash_sync_absent *row = row_of(sync, receipt);
    if (row == NULL) return;
    memset(row, 0, sizeof *row);
    row->receipt = receipt;
}

bool icash_sync_absent_answer(const icash_done *done) {
    return done->status == 0 && done->skipped > 0;
}

static void settle_fetched(icash_sync_sync *sync, uint32_t receipt) {
    for (uint32_t index = 0; index < ICASH_SYNC_FETCHED_CAP; index++) {
        if (sync->fetched[index].receipt == receipt) sync->fetched[index].status = MONEY_RECEIPT_VOID;
    }
}

void icash_sync_absent_answered(icash_sync_sync *sync, const icash_done *done, int64_t seconds) {
    icash_sync_absent *row = row_of(sync, sync->arg.item_id);
    if (row == NULL) return;
    if (!icash_sync_absent_answer(done)) {
        if (done->status == MONEY_RECEIPT_VOID && done->skipped > 0) settle_fetched(sync, row->receipt);
        memset(row, 0, sizeof *row);
        return;
    }
    row->count = icash_sync_add(row->count, 1);
    if (seconds > 0 && row->first_utc == 0) row->first_utc = seconds;
    if (seconds > 0) row->last_utc = seconds;
}

bool icash_sync_absent_pending(const icash_sync_sync *sync, uint32_t receipt) {
    const icash_sync_absent *row = icash_sync_absent_of(sync, receipt);
    return row != NULL && row->count > 0;
}

static bool due(const icash_sync_sync *sync, uint32_t receipt, int64_t seconds) {
    const icash_sync_absent *row = icash_sync_absent_of(sync, receipt);
    if (row == NULL || row->count < ICASH_SYNC_GONE_ANSWERS - 1u || row->first_utc <= 0 || seconds <= 0) return false;
    return seconds - row->first_utc >= ICASH_SYNC_GONE_SPAN_S;
}

bool icash_sync_gone_now(const icash_sync_sync *sync, const outcall_done *done, int64_t seconds) {
    icash_done result;
    if (sync->operation != ICASH_OP_RECEIPT || icash_sync_outcome_of(done->outcome) != OUTCALL_OUTCOME_OK) return false;
    memcpy(&result, done->done_arg, sizeof result);
    if (result.answer == ICASH_ANSWER_LOGGED_IN || result.answer == ICASH_ANSWER_SESSION_LOST) return false;
    if (result.answer == ICASH_ANSWER_SORT_REFUSED || result.answer == ICASH_ANSWER_CHANGE_REFUSED) return false;
    return icash_sync_absent_answer(&result) && due(sync, sync->arg.item_id, seconds);
}
