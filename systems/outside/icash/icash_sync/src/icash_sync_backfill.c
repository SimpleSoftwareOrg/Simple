#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

bool icash_sync_is_backfill(uint16_t operation) {
    return operation == ICASH_OP_BACKFILL || operation == ICASH_OP_LINES;
}

bool icash_sync_backfill_current(const icash_sync_sync *sync) {
    if (sync->operation == ICASH_OP_LINES) return icash_backfill_head(&sync->backfill) == sync->arg.item_id;
    if (sync->operation != ICASH_OP_BACKFILL) return false;
    return icash_backfill_page_is(&sync->backfill, sync->arg.from_utc, sync->arg.mark_utc, sync->arg.offset);
}

void icash_sync_sync_on_backfill_wanted(icash_sync_sync *state, const ev_head *head, const mix_backfill_wanted *event) {
    (void)head;
    if (event->from_night < MIX_NIGHT_MIN || event->to_night > MIX_NIGHT_MAX) return;
    (void)icash_backfill_open(&state->backfill, event->from_night, event->to_night);
}

bool icash_sync_live_open(const icash_sync_sync *sync) {
    return sync->pull_active != 0 || sync->pass_active != 0 || sync->deleted_active != 0 || sync->open_active != 0 ||
           sync->queue_len != 0;
}

bool icash_sync_backfill_due(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc,
                             uint32_t step_s) {
    if (sync == NULL || now_utc <= 0 || icash_sync_live_open(sync)) return false;
    if (!icash_backfill_ready(&sync->backfill, step_s)) return false;
    if (!icash_sync_count_over(sync, ICASH_SYNC_COUNT_PAUSE, step_s)) return false;
    return !icash_sync_running(sync, venue, now_utc);
}
