#include "systems/outside/icash/icash_sync_next/src/icash_sync_plan.h"

enum { ALL_FRESH = (1u << ICASH_SYNC_COUNTS) - 1u };

static const uint32_t no_work = UINT32_MAX;

static icash_wait left_or_wanted(const icash_sync_sync *sync, uint8_t wanted, uint32_t count) {
    return icash_wait_plain(wanted != 0 ? 0u : sync->left_s[count]);
}

static icash_wait until_running(const outside_venue_venue *venue, int64_t now_utc) {
    int64_t opens_utc = icash_running_next_open(venue, now_utc, CLOCKWAKE_DATA_MAX_S);
    icash_wait wait = {.seconds = CLOCKWAKE_DATA_MAX_S, .data_time = true};
    return opens_utc == INT64_MAX ? wait : icash_wait_smaller(wait, icash_wait_data(opens_utc, now_utc));
}

static icash_wait pass_wait(const icash_sync_sync *sync, const icash_sync_world *world, int64_t now_utc) {
    icash_wait running = icash_wait_plain(sync->left_s[ICASH_SYNC_COUNT_PASS_RUNNING]);
    icash_wait idle = icash_wait_plain(sync->left_s[ICASH_SYNC_COUNT_PASS_IDLE]);
    if (sync->pass_wanted != 0) return icash_wait_plain(0);
    if (icash_sync_running(sync, world->venue, now_utc)) return running;
    return icash_wait_smaller(idle, icash_wait_larger(running, until_running(world->venue, now_utc)));
}

static icash_wait detail_wait(const icash_sync_sync *sync, int64_t now_utc) {
    icash_wait pause = icash_wait_plain(sync->left_s[ICASH_SYNC_COUNT_PAUSE]);
    int64_t window = sync->detail_window_utc;
    if (sync->queue_len == 0) return icash_wait_plain(no_work);
    if (sync->detail_calls < ICASH_SYNC_DETAIL_BUDGET) return pause;
    window = window > INT64_MAX - ICASH_SYNC_DETAIL_WINDOW_S ? INT64_MAX : window + ICASH_SYNC_DETAIL_WINDOW_S;
    return icash_wait_larger(pause, icash_wait_data(window, now_utc));
}

static icash_wait backfill_wait(const icash_sync_sync *sync, const icash_sync_world *world, int64_t now_utc) {
    icash_wait wait = icash_wait_plain(sync->backfill.pace_s);
    if (!icash_backfill_work(&sync->backfill) || icash_sync_live_open(sync)) return icash_wait_plain(no_work);
    wait = icash_wait_larger(wait, icash_wait_plain(sync->left_s[ICASH_SYNC_COUNT_PAUSE]));
    if (icash_sync_running(sync, world->venue, now_utc)) wait = icash_wait_larger(wait, icash_wait_plain(ICASH_BACKFILL_EVENT_S));
    return wait;
}

static bool write_waiting(const icash_sync_sync *sync, const outside_money_money *money) {
    icash_sync_plan pick;
    if (money == NULL) return false;
    return icash_sync_pick_category(sync, money, &pick) || icash_sync_pick_push(sync, money, &pick);
}

static bool listing_open(const icash_sync_sync *sync) {
    return sync->pull_active != 0 || sync->pass_active != 0 || sync->deleted_active != 0 || sync->open_active != 0;
}

static icash_wait work_of(const icash_sync_sync *sync, const icash_sync_world *world, int64_t now_utc) {
    icash_wait work;
    if (listing_open(sync) || write_waiting(sync, world->money)) return icash_wait_plain(0);
    work = detail_wait(sync, now_utc);
    work = icash_wait_smaller(work, left_or_wanted(sync, sync->pull_wanted, ICASH_SYNC_COUNT_PULL));
    work = icash_wait_smaller(work, pass_wait(sync, world, now_utc));
    work = icash_wait_smaller(work, left_or_wanted(sync, sync->deleted_wanted, ICASH_SYNC_COUNT_DELETED));
    work = icash_wait_smaller(work, left_or_wanted(sync, sync->open_wanted, ICASH_SYNC_COUNT_OPEN));
    return icash_wait_smaller(work, backfill_wait(sync, world, now_utc));
}

static icash_wait gate_of(const icash_sync_sync *sync) {
    icash_wait retry = icash_wait_plain(sync->left_s[ICASH_SYNC_COUNT_RETRY]);
    icash_wait config = icash_wait_plain(sync->left_s[ICASH_SYNC_COUNT_CONFIG]);
    return sync->not_configured != 0 ? icash_wait_larger(retry, config) : retry;
}

static icash_wait call_of(const icash_sync_sync *sync) {
    return icash_wait_plain(sync->left_s[ICASH_SYNC_COUNT_CALL]);
}

static icash_wait need_of(const icash_sync_sync *sync, const icash_sync_world *world, int64_t time_us) {
    icash_wait unknown = {.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    int64_t now_utc = icash_sync_seconds(time_us);
    icash_wait work;
    if (sync == NULL) return icash_wait_plain(no_work);
    if ((sync->fresh & ALL_FRESH) != 0u || sync->backfill.pace_fresh != 0) return icash_wait_plain(1);
    if (icash_sync_operation_known(sync->operation)) return icash_wait_larger(icash_wait_plain(1), call_of(sync));
    if (time_us == INT64_MIN || now_utc <= 0) return unknown;
    if (icash_sync_tells(sync, world->money)) return icash_wait_plain(1);
    work = work_of(sync, world, now_utc);
    if (work.seconds == no_work) return work;
    return icash_wait_larger(icash_wait_plain(1), icash_wait_larger(gate_of(sync), work));
}

clockwake_need icash_sync_need(const icash_sync_sync *sync, const outside_money_money *money,
                               const outside_venue_venue *venue, int64_t time_us) {
    icash_sync_world world = {.money = money, .venue = venue};
    icash_wait wait = need_of(sync, &world, time_us);
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (wait.seconds == no_work) return none;
    return (clockwake_need){.seconds = wait.seconds, .data_time = wait.data_time};
}
