#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static bool listed_ok(const icash_listed *listed) {
    if (listed->listing < ICASH_LISTING_COMPLETED || listed->listing > ICASH_LISTING_BACKFILL) return false;
    if (listed->count > ICASH_LISTED_IDS || listed->reserved != 0) return false;
    if ((listed->flags & ~(ICASH_LISTED_END | ICASH_LISTED_UNSORTED)) != 0) return false;
    for (uint32_t index = 0; index < ICASH_LISTED_IDS; index++) {
        if ((index < listed->count) != (listed->ids[index] != 0)) return false;
    }
    return true;
}

static bool in_queued(const icash_queued *queued, uint32_t receipt) {
    for (uint32_t index = 0; index < queued->count && index < ICASH_LISTED_IDS; index++) {
        if (queued->ids[index] == receipt) return true;
    }
    return false;
}

static void offer(icash_queued *queued, uint32_t room, uint32_t receipt) {
    if (in_queued(queued, receipt)) return;
    if (queued->count >= ICASH_LISTED_IDS || queued->count >= room) {
        queued->overflow = 1;
        return;
    }
    queued->ids[queued->count] = receipt;
    queued->count++;
}

static uint32_t room_of(const icash_sync_sync *sync) {
    return ICASH_SYNC_QUEUE_CAP - icash_sync_queue_len(sync);
}

static void queue_completed(const icash_sync_sync *sync, const outside_money_money *money, const icash_listed *listed,
                            icash_queued *queued) {
    uint32_t room = room_of(sync);
    for (uint32_t index = 0; index < listed->count; index++) {
        uint32_t receipt = listed->ids[index];
        if (icash_sync_needs_fetch(sync, money, receipt, MONEY_RECEIPT_COMPLETE)) offer(queued, room, receipt);
    }
}

static bool left_open(const icash_listed *listed, uint32_t receipt) {
    uint32_t low = listed->prev_id;
    for (uint32_t index = 0; index < listed->count; index++) {
        if (receipt == listed->ids[index]) return false;
        if (receipt > low && receipt < listed->ids[index]) return true;
        low = listed->ids[index];
    }
    return (listed->flags & ICASH_LISTED_END) != 0 && receipt > low;
}

static void queue_voided(const icash_sync_sync *sync, const outside_money_money *money, icash_queued *queued) {
    uint32_t room = room_of(sync);
    for (uint32_t index = 0; index < ICASH_ABSENT_CAP; index++) {
        uint32_t receipt = sync->absent.rows[index].receipt;
        const money_sales_receipt *kept = outside_money_receipt(money, receipt);
        if (kept == NULL || kept->status != MONEY_RECEIPT_VOID) continue;
        if (icash_absent_count(&sync->absent, receipt) < ICASH_ABSENT_ANSWERS) continue;
        if (!icash_sync_is_queued(sync, receipt)) offer(queued, room, receipt);
    }
}

static void queue_left_open(const icash_sync_sync *sync, const outside_money_money *money, const icash_listed *listed,
                            icash_queued *queued) {
    uint32_t open[ICASH_SYNC_OPEN_SCAN];
    uint32_t room = room_of(sync);
    size_t count = outside_money_open_receipts(money, open, ICASH_SYNC_OPEN_SCAN);
    for (size_t index = 0; index < count && index < ICASH_SYNC_OPEN_SCAN; index++) {
        if (!left_open(listed, open[index])) continue;
        if (icash_sync_needs_fetch(sync, money, open[index], MONEY_RECEIPT_OPEN)) offer(queued, room, open[index]);
    }
    queue_voided(sync, money, queued);
}

void icash_sync_listed_decide(const ev_view *view, const ev_head *head, const icash_listed *event, ev_out *out) {
    const icash_sync_sync *sync = icash_sync_read_sync(view);
    const outside_money_money *money = icash_sync_read_money(view);
    icash_queued queued;
    (void)head;
    if (sync == NULL || money == NULL || !listed_ok(event) || event->listing == ICASH_LISTING_BACKFILL) return;
    memset(&queued, 0, sizeof queued);
    queued.listing = event->listing;
    if (event->listing == ICASH_LISTING_COMPLETED) queue_completed(sync, money, event, &queued);
    else if ((event->flags & ICASH_LISTED_UNSORTED) == 0) queue_left_open(sync, money, event, &queued);
    if (queued.count == 0 && queued.overflow == 0) return;
    if (icash_sync_emit_queued(out, &queued)) icash_sync_after_queued(out, &queued);
}

void icash_sync_sync_on_listed(icash_sync_sync *state, const ev_head *head, const icash_listed *event) {
    (void)head;
    icash_sync_absent_seen(state, event);
    if (event->listing != ICASH_LISTING_BACKFILL || !listed_ok(event)) return;
    if (state->operation != ICASH_OP_BACKFILL || !icash_sync_backfill_current(state)) return;
    for (uint32_t index = 0; index < event->count && index < ICASH_LISTED_IDS; index++) {
        icash_backfill_push(&state->backfill, event->ids[index]);
    }
}
