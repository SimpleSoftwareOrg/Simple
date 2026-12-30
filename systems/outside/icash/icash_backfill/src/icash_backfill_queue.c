#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_backfill/icash_backfill.h"

static uint32_t plus_one(uint32_t count) {
    return count == UINT32_MAX ? count : count + 1u;
}

static uint32_t length_of(const icash_backfill *backfill) {
    return backfill->queue_len < ICASH_BACKFILL_CAP ? backfill->queue_len : ICASH_BACKFILL_CAP;
}

static uint32_t slot_of(const icash_backfill *backfill, uint32_t index) {
    return ((uint32_t)backfill->queue_head + index) % ICASH_BACKFILL_CAP;
}

static bool holds(const icash_backfill *backfill, uint32_t receipt) {
    uint32_t length = length_of(backfill);
    for (uint32_t index = 0; index < length; index++) {
        if (backfill->queue[slot_of(backfill, index)] == receipt) return true;
    }
    return false;
}

void icash_backfill_push(icash_backfill *backfill, uint32_t receipt) {
    if (receipt == 0 || holds(backfill, receipt)) return;
    if (backfill->queue_len >= ICASH_BACKFILL_CAP) {
        backfill->dropped = plus_one(backfill->dropped);
        return;
    }
    backfill->queue[slot_of(backfill, backfill->queue_len)] = receipt;
    backfill->queue_len++;
    backfill->listed = plus_one(backfill->listed);
}

void icash_backfill_pop(icash_backfill *backfill) {
    uint32_t head = slot_of(backfill, 0);
    if (backfill->queue_len == 0) return;
    backfill->queue[head] = 0;
    backfill->queue_head = (head + 1u) % ICASH_BACKFILL_CAP;
    if (backfill->queue_len > ICASH_BACKFILL_CAP) backfill->queue_len = ICASH_BACKFILL_CAP;
    backfill->queue_len--;
    backfill->attempts = 0;
}

uint32_t icash_backfill_head(const icash_backfill *backfill) {
    if (backfill == NULL || backfill->queue_len == 0) return 0;
    return backfill->queue[slot_of(backfill, 0)];
}

static bool window_set(const icash_backfill *backfill) {
    return backfill->listing != 0 && backfill->from_utc > 0 && backfill->until_utc > backfill->from_utc;
}

bool icash_backfill_page_is(const icash_backfill *backfill, int64_t from_utc, int64_t mark_utc, uint32_t offset) {
    if (!window_set(backfill)) return false;
    return from_utc == backfill->from_utc && mark_utc == backfill->until_utc - 1 && offset == backfill->offset;
}

bool icash_backfill_work(const icash_backfill *backfill) {
    if (backfill->queue_len > 0) return true;
    return window_set(backfill) && ICASH_BACKFILL_CAP - length_of(backfill) >= ICASH_BACKFILL_PAGE_ROWS;
}

static void restart(icash_backfill *backfill, int64_t from_utc, int64_t until_utc) {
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

static int64_t night_start(int32_t night) {
    return eutime_night_start_utc(night, ICASH_BACKFILL_UTC_OFFSET_S);
}

bool icash_backfill_nights_fit(int32_t from_night, int32_t to_night) {
    if (to_night < from_night || (int64_t)to_night - from_night >= ICASH_BACKFILL_NIGHTS_MAX) return false;
    return night_start(from_night) > 0 && night_start(to_night + 1) > night_start(from_night);
}

void icash_backfill_open(icash_backfill *backfill, int32_t from_night, int32_t to_night) {
    restart(backfill, night_start(from_night), night_start(to_night + 1));
}

void icash_backfill_page(const icash_backfill *backfill, int64_t *from_utc, int64_t *mark_utc, uint32_t *offset) {
    *from_utc = backfill->from_utc;
    *mark_utc = backfill->until_utc - 1;
    *offset = backfill->offset;
}
