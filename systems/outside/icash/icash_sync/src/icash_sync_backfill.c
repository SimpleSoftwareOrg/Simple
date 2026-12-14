#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static uint32_t length_of(const icash_sync_backfill *backfill) {
    return backfill->queue_len < ICASH_SYNC_BACKFILL_CAP ? backfill->queue_len : ICASH_SYNC_BACKFILL_CAP;
}

static uint32_t slot_of(const icash_sync_backfill *backfill, uint32_t index) {
    return ((uint32_t)backfill->queue_head + index) % ICASH_SYNC_BACKFILL_CAP;
}

static bool holds(const icash_sync_backfill *backfill, uint32_t receipt) {
    uint32_t length = length_of(backfill);
    for (uint32_t index = 0; index < length; index++) {
        if (backfill->queue[slot_of(backfill, index)] == receipt) return true;
    }
    return false;
}

void icash_sync_backfill_push(icash_sync_backfill *backfill, uint32_t receipt) {
    if (receipt == 0 || holds(backfill, receipt)) return;
    if (backfill->queue_len >= ICASH_SYNC_BACKFILL_CAP) {
        backfill->dropped = icash_sync_add(backfill->dropped, 1);
        return;
    }
    backfill->queue[slot_of(backfill, backfill->queue_len)] = receipt;
    backfill->queue_len++;
    backfill->listed = icash_sync_add(backfill->listed, 1);
}

void icash_sync_backfill_pop(icash_sync_backfill *backfill) {
    uint32_t head = backfill->queue_head % ICASH_SYNC_BACKFILL_CAP;
    if (backfill->queue_len == 0) return;
    backfill->queue[head] = 0;
    backfill->queue_head = (uint16_t)((head + 1u) % ICASH_SYNC_BACKFILL_CAP);
    backfill->queue_len = (uint16_t)(length_of(backfill) - 1u);
    backfill->attempts = 0;
}

uint32_t icash_sync_backfill_head(const icash_sync_sync *sync) {
    if (sync == NULL || sync->backfill.queue_len == 0) return 0;
    return sync->backfill.queue[slot_of(&sync->backfill, 0)];
}

bool icash_sync_is_backfill(uint16_t operation) {
    return operation == ICASH_OP_BACKFILL || operation == ICASH_OP_LINES;
}

static bool window_set(const icash_sync_backfill *backfill) {
    return backfill->listing != 0 && backfill->from_utc > 0 && backfill->until_utc > backfill->from_utc;
}

bool icash_sync_backfill_current(const icash_sync_sync *sync) {
    const icash_sync_backfill *backfill = &sync->backfill;
    if (sync->operation == ICASH_OP_LINES) return icash_sync_backfill_head(sync) == sync->arg.item_id;
    if (sync->operation != ICASH_OP_BACKFILL || !window_set(backfill)) return false;
    return sync->arg.from_utc == backfill->from_utc && sync->arg.mark_utc == backfill->until_utc - 1 &&
           sync->arg.offset == backfill->offset;
}

static bool night_known(int32_t night) {
    return night >= MIX_NIGHT_MIN && night <= MIX_NIGHT_MAX;
}

static bool window_of(const mix_backfill_wanted *event, int64_t *from_utc, int64_t *until_utc) {
    int32_t nights;
    if (!night_known(event->from_night) || !night_known(event->to_night)) return false;
    nights = event->to_night - event->from_night + 1;
    if (nights < 1 || nights > ICASH_SYNC_BACKFILL_NIGHTS_MAX) return false;
    *from_utc = eutime_night_start_utc(event->from_night, ICASH_SYNC_UTC_OFFSET_S);
    *until_utc = eutime_night_start_utc(event->to_night + 1, ICASH_SYNC_UTC_OFFSET_S);
    return *from_utc > 0 && *until_utc > *from_utc;
}

void icash_sync_sync_on_backfill_wanted(icash_sync_sync *state, const ev_head *head, const mix_backfill_wanted *event) {
    icash_sync_backfill *backfill = &state->backfill;
    int64_t from_utc = 0, until_utc = 0;
    (void)head;
    if (!window_of(event, &from_utc, &until_utc)) return;
    memset(backfill->queue, 0, sizeof backfill->queue);
    backfill->from_utc = from_utc;
    backfill->until_utc = until_utc;
    backfill->offset = 0;
    backfill->listed = 0;
    backfill->fetched = 0;
    backfill->dropped = 0;
    backfill->asked = 0;
    backfill->queue_head = 0;
    backfill->queue_len = 0;
    backfill->listing = 1;
    backfill->attempts = 0;
}

void icash_sync_backfill_started(icash_sync_sync *sync) {
    sync->backfill.asked = icash_sync_add(sync->backfill.asked, 1);
    sync->backfill.pace_s = ICASH_SYNC_BACKFILL_PACE_S;
    sync->backfill.pace_fresh = 1;
}

uint32_t icash_sync_backfill_left(const icash_sync_sync *sync, uint32_t step_s) {
    const icash_sync_backfill *backfill = &sync->backfill;
    if (backfill->pace_fresh != 0) return backfill->pace_s;
    return backfill->pace_s > step_s ? backfill->pace_s - step_s : 0u;
}

void icash_sync_backfill_tick(icash_sync_sync *sync, uint32_t step_s) {
    sync->backfill.pace_s = icash_sync_backfill_left(sync, step_s);
    sync->backfill.pace_fresh = 0;
}

bool icash_sync_backfill_work(const icash_sync_sync *sync) {
    const icash_sync_backfill *backfill = &sync->backfill;
    if (backfill->queue_len > 0) return true;
    return window_set(backfill) && ICASH_SYNC_BACKFILL_CAP - length_of(backfill) >= ICASH_SYNC_PAGE_ROWS;
}

bool icash_sync_backfill_due(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc,
                             uint32_t step_s) {
    if (sync == NULL || now_utc <= 0 || !icash_sync_backfill_work(sync)) return false;
    if (icash_sync_backfill_left(sync, step_s) != 0) return false;
    if (!icash_sync_count_over(sync, ICASH_SYNC_COUNT_PAUSE, step_s)) return false;
    return !icash_sync_running(sync, venue, now_utc);
}
