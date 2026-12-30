#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_fuzz.h"

enum { CAP = ICASH_BACKFILL_CAP, PACE_S = 6, BASE_S = 60, TOP_S = 900, LIMITED_S = 600, WAIT_TOP_S = 3600,
       STREAK_TOP = 8, ATTEMPTS_TOP = 3, NIGHTS_TOP = 92, OFFSET_S = 7200 };

static uint32_t plus(uint32_t total, uint32_t more) {
    return more > UINT32_MAX - total ? UINT32_MAX : total + more;
}

static uint32_t length_of(const icash_backfill *backfill) {
    return backfill->queue_len < CAP ? backfill->queue_len : CAP;
}

static uint32_t head_of(const icash_backfill *backfill) {
    return backfill->queue_len == 0 ? 0u : backfill->queue[backfill->queue_head % CAP];
}

static bool window_set(const icash_backfill *backfill) {
    return backfill->listing != 0 && backfill->from_utc > 0 && backfill->until_utc > backfill->from_utc;
}

bool fuzz_backfill_current(const icash_sync_sync *sync) {
    const icash_backfill *backfill = &sync->backfill;
    if (sync->operation == ICASH_OP_LINES) return head_of(backfill) == sync->arg.item_id;
    if (sync->operation != ICASH_OP_BACKFILL || !window_set(backfill)) return false;
    return sync->arg.from_utc == backfill->from_utc && sync->arg.mark_utc == backfill->until_utc - 1 &&
           sync->arg.offset == backfill->offset;
}

static void pop(icash_backfill *backfill) {
    uint32_t head = backfill->queue_head % CAP;
    if (backfill->queue_len == 0) return;
    backfill->queue[head] = 0;
    backfill->queue_head = (head + 1u) % CAP;
    if (backfill->queue_len > CAP) backfill->queue_len = CAP;
    backfill->queue_len--;
    backfill->attempts = 0;
}

static void push(icash_backfill *backfill, uint32_t receipt) {
    uint32_t length = length_of(backfill);
    if (receipt == 0) return;
    for (uint32_t index = 0; index < length; index++) {
        if (backfill->queue[(backfill->queue_head + index) % CAP] == receipt) return;
    }
    if (backfill->queue_len >= CAP) {
        backfill->dropped = plus(backfill->dropped, 1);
        return;
    }
    backfill->queue[(backfill->queue_head + backfill->queue_len) % CAP] = receipt;
    backfill->queue_len++;
    backfill->listed = plus(backfill->listed, 1);
}

static uint32_t doubling(uint8_t streak) {
    uint32_t shift = streak > STREAK_TOP ? STREAK_TOP - 1u : (streak > 0 ? streak - 1u : 0u);
    uint32_t delay = (uint32_t)BASE_S << shift;
    return delay < TOP_S ? delay : TOP_S;
}

static void pace(icash_backfill *backfill, uint32_t seconds) {
    backfill->pace_s = seconds;
    backfill->pace_fresh = 1;
}

static void attempt(icash_backfill *backfill, uint16_t operation) {
    if (backfill->attempts < UINT8_MAX) backfill->attempts++;
    if (backfill->attempts < ATTEMPTS_TOP) return;
    backfill->attempts = 0;
    if (operation == ICASH_OP_BACKFILL) {
        backfill->listing = 0;
        return;
    }
    pop(backfill);
    backfill->dropped = plus(backfill->dropped, 1);
}

static uint32_t limited(uint16_t retry_after_s) {
    if (retry_after_s == 0) return LIMITED_S;
    return retry_after_s < WAIT_TOP_S ? retry_after_s : WAIT_TOP_S;
}

static bool unreadable(uint8_t outcome) {
    return outcome == OUTCALL_OUTCOME_REFUSED || outcome == OUTCALL_OUTCOME_BAD_ANSWER ||
           outcome == OUTCALL_OUTCOME_TOO_LARGE;
}

static void fine(icash_backfill *backfill, uint16_t operation, const icash_done *done) {
    if (operation == ICASH_OP_LINES) {
        pop(backfill);
        backfill->fetched = plus(backfill->fetched, 1);
        return;
    }
    backfill->attempts = 0;
    if ((done->flags & ICASH_DONE_END) != 0 || done->rows == 0) backfill->listing = 0;
    else backfill->offset = plus(backfill->offset, done->rows);
}

static bool relogin(const icash_done *done) {
    return done->answer == ICASH_ANSWER_LOGGED_IN || done->answer == ICASH_ANSWER_SESSION_LOST;
}

static void back_off(icash_backfill *backfill) {
    if (backfill->streak < STREAK_TOP) backfill->streak++;
    else backfill->streak = STREAK_TOP;
    pace(backfill, doubling(backfill->streak));
}

void fuzz_backfill_end(icash_backfill *backfill, const icash_sync_sync *before, const icash_ended *ended) {
    icash_done done;
    uint8_t outcome = ended->outcome;
    bool current = fuzz_backfill_current(before);
    memcpy(&done, ended->done, sizeof done);
    if (outcome > OUTCALL_OUTCOME_LOST) outcome = OUTCALL_OUTCOME_UNKNOWN;
    if (ended->note == ICASH_NOTE_NOT_CONFIGURED) {
        pace(backfill, TOP_S);
    } else if (relogin(&done)) {
        if ((done.flags & ICASH_DONE_LOGIN_ASKED) == 0) back_off(backfill);
    } else if (outcome == OUTCALL_OUTCOME_OK) {
        backfill->streak = 0;
        if (current) fine(backfill, before->operation, &done);
    } else if (outcome == OUTCALL_OUTCOME_LIMITED) {
        pace(backfill, limited(ended->retry_after_s));
    } else {
        back_off(backfill);
        if (current && unreadable(outcome)) attempt(backfill, before->operation);
    }
}

void fuzz_backfill_started(icash_backfill *backfill) {
    backfill->asked = plus(backfill->asked, 1);
    pace(backfill, PACE_S);
}

void fuzz_backfill_tick(icash_backfill *backfill, uint32_t step_s) {
    if (backfill->pace_fresh == 0) backfill->pace_s = backfill->pace_s > step_s ? backfill->pace_s - step_s : 0u;
    backfill->pace_fresh = 0;
}

static bool listed_whole(const icash_listed *listed) {
    if (listed->listing != ICASH_LISTING_BACKFILL || listed->count > ICASH_LISTED_IDS || listed->reserved != 0) return false;
    if (listed->flags > ICASH_LISTED_FLAGS_MAX) return false;
    for (uint32_t index = 0; index < ICASH_LISTED_IDS; index++) {
        if ((index < listed->count) != (listed->ids[index] != 0)) return false;
    }
    return true;
}

void fuzz_backfill_listed(icash_backfill *backfill, const icash_sync_sync *before, const icash_listed *listed) {
    if (!listed_whole(listed) || before->operation != ICASH_OP_BACKFILL || !fuzz_backfill_current(before)) return;
    for (uint32_t index = 0; index < listed->count; index++) push(backfill, listed->ids[index]);
}

static bool nights_fit(const mix_backfill_wanted *wanted) {
    if (wanted->from_night < MIX_NIGHT_MIN || wanted->from_night > MIX_NIGHT_MAX) return false;
    if (wanted->to_night < MIX_NIGHT_MIN || wanted->to_night > MIX_NIGHT_MAX) return false;
    return wanted->to_night >= wanted->from_night && wanted->to_night - wanted->from_night < NIGHTS_TOP;
}

void fuzz_backfill_wanted(icash_backfill *backfill, const mix_backfill_wanted *wanted) {
    int64_t from_utc, until_utc;
    if (!nights_fit(wanted)) return;
    from_utc = eutime_night_start_utc(wanted->from_night, OFFSET_S);
    until_utc = eutime_night_start_utc(wanted->to_night + 1, OFFSET_S);
    if (from_utc <= 0 || until_utc <= from_utc) return;
    memset(backfill, 0, offsetof(icash_backfill, pace_s));
    memset(backfill->queue, 0, sizeof backfill->queue);
    backfill->from_utc = from_utc;
    backfill->until_utc = until_utc;
    backfill->asked = 0;
    backfill->queue_head = 0;
    backfill->queue_len = 0;
    backfill->listing = 1;
    backfill->attempts = 0;
}

static bool live_open(const icash_sync_sync *sync) {
    if (sync->pull_active != 0 || sync->pass_active != 0 || sync->queue_len != 0) return true;
    return sync->deleted_active != 0 || sync->open_active != 0;
}

bool fuzz_backfill_due(const icash_sync_sync *sync, uint32_t step_s, int64_t now_utc) {
    const icash_backfill *backfill = &sync->backfill;
    uint32_t left = backfill->pace_s > step_s ? backfill->pace_s - step_s : 0u;
    bool room = window_set(backfill) && CAP - length_of(backfill) >= ICASH_SYNC_PAGE_ROWS;
    if (backfill->pace_fresh != 0) left = backfill->pace_s;
    if (live_open(sync) || (backfill->queue_len == 0 && !room)) return false;
    if (left != 0 || icash_sync_fuzz_left_after(sync, ICASH_SYNC_COUNT_PAUSE, step_s) != 0) return false;
    return !icash_sync_running(sync, icash_sync_fuzz_host_venue(), now_utc);
}

bool fuzz_backfill_picked(const icash_sync_sync *sync, const icash_started *started) {
    const icash_backfill *backfill = &sync->backfill;
    icash_arg arg;
    memcpy(&arg, started->arg, sizeof arg);
    if (backfill->queue_len > 0) return started->operation == ICASH_OP_LINES && arg.item_id == head_of(backfill);
    return started->operation == ICASH_OP_BACKFILL && arg.from_utc == backfill->from_utc &&
           arg.mark_utc == backfill->until_utc - 1 && arg.offset == backfill->offset;
}
