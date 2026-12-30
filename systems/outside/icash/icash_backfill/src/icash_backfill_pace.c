#include "systems/outside/icash/icash_backfill/icash_backfill.h"

static uint32_t plus_one(uint32_t count) {
    return count == UINT32_MAX ? count : count + 1u;
}

uint32_t icash_backfill_left(const icash_backfill *backfill, uint32_t step_s) {
    if (backfill->pace_fresh != 0) return backfill->pace_s;
    return backfill->pace_s > step_s ? backfill->pace_s - step_s : 0u;
}

bool icash_backfill_ready(const icash_backfill *backfill, uint32_t step_s) {
    return icash_backfill_work(backfill) && icash_backfill_left(backfill, step_s) == 0;
}

void icash_backfill_wait(icash_backfill *backfill, uint32_t seconds) {
    backfill->pace_s = seconds;
    backfill->pace_fresh = 1;
}

void icash_backfill_started(icash_backfill *backfill) {
    backfill->asked = plus_one(backfill->asked);
    icash_backfill_wait(backfill, ICASH_BACKFILL_PACE_S);
}

void icash_backfill_tick(icash_backfill *backfill, uint32_t step_s) {
    backfill->pace_s = icash_backfill_left(backfill, step_s);
    backfill->pace_fresh = 0;
}

void icash_backfill_limited(icash_backfill *backfill, uint32_t retry_after_s) {
    if (retry_after_s == 0) icash_backfill_wait(backfill, ICASH_BACKFILL_LIMITED_S);
    else if (retry_after_s < ICASH_BACKFILL_WAIT_MAX_S) icash_backfill_wait(backfill, retry_after_s);
    else icash_backfill_wait(backfill, ICASH_BACKFILL_WAIT_MAX_S);
}

static const uint32_t icash_backfill_backoff_factor = 2u;

void icash_backfill_failed(icash_backfill *backfill) {
    uint32_t delay = ICASH_BACKFILL_BASE_S;
    if (backfill->streak < ICASH_BACKFILL_STREAK_MAX) backfill->streak++;
    else backfill->streak = ICASH_BACKFILL_STREAK_MAX;
    for (uint8_t step = 1; step < backfill->streak && delay < ICASH_BACKFILL_TOP_S; step++) {
        delay *= icash_backfill_backoff_factor;
    }
    icash_backfill_wait(backfill, delay < ICASH_BACKFILL_TOP_S ? delay : ICASH_BACKFILL_TOP_S);
}

void icash_backfill_page_done(icash_backfill *backfill, bool last, uint32_t rows) {
    backfill->streak = 0;
    backfill->attempts = 0;
    if (last || rows == 0) backfill->listing = 0;
    else backfill->offset = backfill->offset > UINT32_MAX - rows ? UINT32_MAX : backfill->offset + rows;
}

void icash_backfill_lines_done(icash_backfill *backfill) {
    backfill->streak = 0;
    icash_backfill_pop(backfill);
    backfill->fetched = plus_one(backfill->fetched);
}

void icash_backfill_unreadable(icash_backfill *backfill, bool page) {
    if (backfill->attempts < UINT8_MAX) backfill->attempts++;
    if (backfill->attempts < ICASH_BACKFILL_ATTEMPTS_MAX) return;
    backfill->attempts = 0;
    if (page) {
        backfill->listing = 0;
        return;
    }
    icash_backfill_pop(backfill);
    backfill->dropped = plus_one(backfill->dropped);
}

void icash_backfill_refused(icash_backfill *backfill, bool counted, bool page) {
    icash_backfill_failed(backfill);
    if (counted) icash_backfill_unreadable(backfill, page);
}
