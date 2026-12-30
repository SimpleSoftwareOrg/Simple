#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_sync_next/src/icash_sync_plan.h"

static bool may_start(const icash_sync_sync *sync, const icash_sync_clock *clock) {
    if (clock->now_utc <= 0 || sync->operation != ICASH_SYNC_OPERATION_NONE) return false;
    if (!icash_sync_count_over(sync, ICASH_SYNC_COUNT_RETRY, clock->step_s)) return false;
    return sync->not_configured == 0 || icash_sync_count_over(sync, ICASH_SYNC_COUNT_CONFIG, clock->step_s);
}

static bool window_over(int64_t window_utc, int64_t now_utc) {
    if (now_utc < INT64_MIN + ICASH_SYNC_DETAIL_WINDOW_S) return false;
    return now_utc - ICASH_SYNC_DETAIL_WINDOW_S >= window_utc;
}

bool icash_sync_detail_due(const icash_sync_sync *sync, const icash_sync_clock *clock) {
    if (sync->queue_len == 0 || !icash_sync_count_over(sync, ICASH_SYNC_COUNT_PAUSE, clock->step_s)) return false;
    return sync->detail_calls < ICASH_SYNC_DETAIL_BUDGET || window_over(sync->detail_window_utc, clock->now_utc);
}

static bool page_waits_for_details(const icash_sync_sync *sync, const icash_sync_clock *clock) {
    uint32_t room = ICASH_SYNC_QUEUE_CAP - ICASH_SYNC_PAGE_ROWS;
    return sync->queue_len > room && icash_sync_detail_due(sync, clock);
}

bool icash_sync_running(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc) {
    if (sync == NULL || now_utc <= 0) return false;
    if (sync->newest_utc > 0 && now_utc - sync->newest_utc < ICASH_SYNC_ACTIVE_S) return true;
    return icash_running_open(venue, now_utc);
}

static uint8_t sort_flags(const icash_sync_sync *sync, bool unsorted) {
    return (sync->sort_off != 0 ? ICASH_ARG_SORT_OFF : 0) | (unsorted ? ICASH_ARG_UNSORTED : 0);
}

static bool next_page(const icash_sync_sync *sync, icash_sync_plan *pick) {
    icash_arg *arg = &pick->arg;
    bool groups = sync->pull_phase == ICASH_SYNC_PHASE_GROUPS;
    pick->operation = groups ? ICASH_OP_GROUPS : ICASH_OP_ITEMS;
    arg->offset = sync->pull_offset;
    arg->prev_id = sync->pull_prev;
    arg->count = sync->pull_count;
    if (groups) arg->flags = sync->pull_unsorted != 0 ? ICASH_ARG_UNSORTED : 0;
    else arg->flags = sort_flags(sync, sync->pull_unsorted != 0);
    return true;
}

bool icash_sync_pull_first_page(icash_sync_plan *pick) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_GROUPS;
    arg->offset = 0;
    arg->prev_id = 0;
    arg->count = 0;
    arg->flags = 0;
    return true;
}

static void completed(const icash_sync_sync *sync, icash_sync_plan *pick, int64_t from_utc, uint32_t offset) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_COMPLETED;
    arg->from_utc = from_utc;
    arg->offset = offset;
    arg->mark_utc = offset == 0 && sync->queue_len == 0 ? sync->mark_utc : 0;
}

static bool next_completed(const icash_sync_sync *sync, icash_sync_plan *pick) {
    completed(sync, pick, sync->pass_from_utc, sync->pass_offset);
    if (sync->pass_pages == 0) return true;
    pick->arg.mark_utc = 0;
    pick->arg.flags = ICASH_ARG_GO_ON;
    return true;
}

static bool deleted(icash_sync_plan *pick, int64_t from_utc, uint32_t offset) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_DELETED;
    arg->from_utc = from_utc;
    arg->offset = offset;
    return true;
}

static bool open_list(icash_sync_plan *pick, uint32_t offset, uint32_t prev, bool unsorted) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_OPEN;
    arg->offset = offset;
    arg->prev_id = prev;
    arg->flags = unsorted ? ICASH_ARG_UNSORTED : 0;
    return true;
}

static bool pick_write(const icash_sync_sync *sync, const icash_sync_world *world, icash_sync_plan *pick) {
    if (world->money == NULL) return false;
    return icash_sync_pick_category(sync, world->money, pick) || icash_sync_pick_push(sync, world->money, pick);
}

static bool pick_running(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                         icash_sync_plan *pick) {
    if (sync->pull_active != 0) return next_page(sync, pick);
    if (pick_write(sync, world, pick)) return true;
    if (sync->pass_active != 0 && !page_waits_for_details(sync, clock)) {
        return next_completed(sync, pick);
    }
    if (sync->pass_active != 0) return false;
    if (sync->deleted_active != 0) return deleted(pick, sync->deleted_from_utc, sync->deleted_offset);
    if (sync->open_active != 0) return open_list(pick, sync->open_offset, sync->open_prev, sync->open_unsorted != 0);
    return false;
}

static int64_t before_repeated_hour(int64_t from_utc) {
    int32_t offset_s = eutime_offset_s(from_utc, ICASH_SYNC_UTC_OFFSET_S);
    int32_t hour_later_s = eutime_offset_s(from_utc + ICASH_SYNC_REPEATED_S, ICASH_SYNC_UTC_OFFSET_S);
    return hour_later_s < offset_s ? from_utc - ICASH_SYNC_REPEATED_S : from_utc;
}

static int64_t pass_from(const outside_money_money *money) {
    int64_t taken = outside_money_sales_taken_up_to(money);
    if (taken <= 0) return 0;
    return taken - ICASH_SYNC_OVERLAP_S > 1 ? before_repeated_hour(taken - ICASH_SYNC_OVERLAP_S) : 1;
}

static bool pass_due(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock) {
    uint32_t count = ICASH_SYNC_COUNT_PASS_IDLE;
    if (sync->pass_wanted != 0) return true;
    if (icash_sync_running(sync, world->venue, clock->now_utc)) count = ICASH_SYNC_COUNT_PASS_RUNNING;
    return icash_sync_count_over(sync, count, clock->step_s);
}

static bool side_due(const icash_sync_sync *sync, uint8_t wanted, uint32_t count, uint32_t step_s) {
    return wanted != 0 || icash_sync_count_over(sync, count, step_s);
}

static bool pick_due(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                     icash_sync_plan *pick) {
    if (icash_sync_detail_due(sync, clock)) {
        pick->operation = ICASH_OP_RECEIPT;
        pick->arg.item_id = icash_sync_queue_head(sync);
        return true;
    }
    if (side_due(sync, sync->pull_wanted, ICASH_SYNC_COUNT_PULL, clock->step_s)) return icash_sync_pull_first_page(pick);
    if (pass_due(sync, world, clock)) {
        completed(sync, pick, pass_from(world->money), 0);
        return true;
    }
    if (side_due(sync, sync->deleted_wanted, ICASH_SYNC_COUNT_DELETED, clock->step_s)) {
        return deleted(pick, before_repeated_hour(clock->now_utc - ICASH_SYNC_DELETED_WINDOW_S), 0);
    }
    if (side_due(sync, sync->open_wanted, ICASH_SYNC_COUNT_OPEN, clock->step_s)) return open_list(pick, 0, 0, false);
    return false;
}

static bool pick_backfill(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                          icash_sync_plan *pick) {
    const icash_backfill *backfill = &sync->backfill;
    if (!icash_sync_backfill_due(sync, world->venue, clock->now_utc, clock->step_s)) return false;
    pick->operation = backfill->queue_len > 0 ? ICASH_OP_LINES : ICASH_OP_BACKFILL;
    if (backfill->queue_len > 0) pick->arg.item_id = icash_backfill_head(backfill);
    else icash_backfill_page(backfill, &pick->arg.from_utc, &pick->arg.mark_utc, &pick->arg.offset);
    return true;
}

static bool pick_any(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                     icash_sync_plan *pick) {
    if (pick_running(sync, world, clock, pick) || pick_due(sync, world, clock, pick)) return true;
    return pick_backfill(sync, world, clock, pick);
}

static uint32_t next_call(uint32_t call) {
    return call == UINT32_MAX ? 1u : call + 1u;
}

bool icash_sync_pick(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                     icash_started *chosen) {
    icash_sync_plan pick;
    if (sync == NULL || world == NULL || clock == NULL || chosen == NULL || !may_start(sync, clock)) return false;
    memset(&pick, 0, sizeof pick);
    pick.arg.now_utc = clock->now_utc;
    if (!pick_any(sync, world, clock, &pick)) return false;
    memset(chosen, 0, sizeof *chosen);
    chosen->call = next_call(sync->call);
    chosen->operation = pick.operation;
    memcpy(chosen->arg, &pick.arg, sizeof pick.arg);
    return true;
}
