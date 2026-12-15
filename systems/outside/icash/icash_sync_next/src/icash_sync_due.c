#include "systems/outside/icash/icash_sync_next/icash_sync_next.h"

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
