#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static void finish_pull(icash_sync_sync *sync) {
    sync->pull_active = 0;
    sync->pulled = 1;
    sync->pull_before_push = 0;
}

static void enter_items(icash_sync_sync *sync) {
    sync->pull_phase = ICASH_SYNC_PHASE_ITEMS;
    sync->pull_offset = 0;
    sync->pull_prev = 0;
    sync->pull_count = 0;
    sync->pull_unsorted = sync->sort_off;
}

static void move_pull_cursor(icash_sync_sync *sync, const icash_done *done) {
    sync->pull_offset = icash_sync_add(sync->pull_offset, done->rows);
    sync->pull_prev = done->last_id;
    sync->pull_count = icash_sync_add(sync->pull_count, done->put);
    if ((done->flags & ICASH_DONE_UNSORTED) != 0) sync->pull_unsorted = 1;
}

static void judge_list(icash_sync_sync *sync, const icash_done *done, uint32_t which, int64_t seconds) {
    if (icash_list_whole(done, sync->pull_offset, sync->pull_count)) icash_sync_doubt_listed(sync, which, seconds);
    else icash_sync_doubt_cut(sync, which);
}

static void items_done(icash_sync_sync *sync, const icash_done *done, int64_t seconds) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        judge_list(sync, done, ICASH_SYNC_ADD_ITEM, seconds);
        finish_pull(sync);
        return;
    }
    move_pull_cursor(sync, done);
    if (sync->pull_offset < (uint32_t)ICASH_SYNC_PULL_PAGES_MAX * ICASH_SYNC_PAGE_ROWS) return;
    icash_sync_doubt_cut(sync, ICASH_SYNC_ADD_ITEM);
    finish_pull(sync);
}

static bool group_list_concluded(const icash_sync_sync *sync, const icash_done *done) {
    uint64_t seen = (uint64_t)sync->pull_offset + done->rows;
    return (uint64_t)sync->pull_count + done->put > 0 && done->total > 0 && seen == done->total;
}

static void groups_done(icash_sync_sync *sync, const icash_done *done, int64_t seconds) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        if (group_list_concluded(sync, done)) {
            sync->groups_listed = 1;
            sync->groups_before_push = 0;
        }
        judge_list(sync, done, ICASH_SYNC_ADD_GROUP, seconds);
        enter_items(sync);
        return;
    }
    move_pull_cursor(sync, done);
    if (sync->pull_offset < (uint32_t)ICASH_SYNC_GROUP_PAGES_MAX * ICASH_SYNC_PAGE_ROWS) return;
    icash_sync_doubt_cut(sync, ICASH_SYNC_ADD_GROUP);
    enter_items(sync);
}

static void raise_mark(icash_sync_sync *sync, int64_t up_to_utc) {
    if (sync->pass_overflow == 0 && up_to_utc > sync->mark_utc) sync->mark_utc = up_to_utc;
}

static int64_t settled_utc(const icash_sync_sync *sync) {
    if (sync->pass_listed_utc < INT64_MIN + ICASH_SYNC_COMPLETE_LAG_S) return 0;
    return sync->pass_listed_utc - ICASH_SYNC_COMPLETE_LAG_S;
}

static void end_pass(icash_sync_sync *sync) {
    sync->pass_active = 0;
    raise_mark(sync, settled_utc(sync));
}

static void stop_pass(icash_sync_sync *sync) {
    int64_t settled = settled_utc(sync);
    sync->pass_active = 0;
    raise_mark(sync, sync->pass_from_utc < settled ? sync->pass_from_utc : settled);
}

static void note_untimely(icash_sync_sync *sync) {
    if (sync->pass_pages > 0) sync->pass_overflow = 1;
    sync->pass_untimely = 1;
}

static bool goes_on(icash_sync_sync *sync, const icash_done *done) {
    if ((done->flags & ICASH_DONE_UNSORTED) != 0) note_untimely(sync);
    if (sync->pass_untimely != 0 || done->newest_utc == INT64_MIN || done->newest_utc - 1 <= sync->pass_from_utc) return false;
    sync->pass_from_utc = done->newest_utc - 1;
    sync->pass_offset = 0;
    return true;
}

static void completed_done(icash_sync_sync *sync, const icash_done *done) {
    if (done->newest_utc > sync->newest_utc) sync->newest_utc = done->newest_utc;
    if (sync->arg.mark_utc > 0 && sync->mark_utc <= sync->arg.mark_utc) sync->mark_utc = 0;
    if ((done->flags & ICASH_DONE_END) != 0) {
        end_pass(sync);
        return;
    }
    if (!goes_on(sync, done)) sync->pass_offset = icash_sync_add(sync->pass_offset, done->rows);
    if (sync->pass_pages < UINT16_MAX) sync->pass_pages++;
    if (sync->pass_pages >= ICASH_SYNC_PASS_PAGES_MAX) stop_pass(sync);
}

static void deleted_done(icash_sync_sync *sync, const icash_done *done) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        sync->deleted_active = 0;
        return;
    }
    sync->deleted_offset = icash_sync_add(sync->deleted_offset, done->rows);
    if (sync->deleted_offset >= (uint32_t)ICASH_SYNC_SIDE_PAGES_MAX * ICASH_SYNC_PAGE_ROWS) sync->deleted_active = 0;
}

static void open_done(icash_sync_sync *sync, const icash_done *done) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        sync->open_active = 0;
        return;
    }
    sync->open_offset = icash_sync_add(sync->open_offset, done->rows);
    sync->open_prev = done->last_id;
    if ((done->flags & ICASH_DONE_UNSORTED) != 0) sync->open_unsorted = 1;
    if (sync->open_offset >= (uint32_t)ICASH_SYNC_SIDE_PAGES_MAX * ICASH_SYNC_PAGE_ROWS) sync->open_active = 0;
}

static void receipt_done(icash_sync_sync *sync, const icash_done *done) {
    if (sync->queue_len > 0 && icash_sync_queue_head(sync) == sync->arg.item_id) icash_sync_queue_pop(sync);
    icash_sync_remember(sync, sync->arg.item_id, done->status);
    sync->head_attempts = 0;
}

static void apply_operation(icash_sync_sync *sync, const icash_done *done, int64_t seconds) {
    uint16_t operation = sync->operation;
    if (operation == ICASH_OP_GROUPS) groups_done(sync, done, seconds);
    if (operation == ICASH_OP_ITEMS) items_done(sync, done, seconds);
    if (operation == ICASH_OP_COMPLETED) completed_done(sync, done);
    if (operation == ICASH_OP_DELETED) deleted_done(sync, done);
    if (operation == ICASH_OP_OPEN) open_done(sync, done);
    if (operation == ICASH_OP_RECEIPT) receipt_done(sync, done);
}

void icash_sync_succeed(icash_sync_sync *sync, const icash_done *done, int64_t seconds) {
    icash_sync_stamp(&sync->last_ok_utc, seconds);
    sync->fail_streak = 0;
    sync->limited_streak = 0;
    sync->not_configured = 0;
    sync->relogins = 0;
    sync->skipped = icash_sync_add(sync->skipped, done->skipped);
    apply_operation(sync, done, seconds);
    if (sync->operation == ICASH_OP_RECEIPT) icash_sync_absent_answered(sync, done, seconds);
    if (icash_sync_is_write(sync->operation)) sync->pull_wanted = 1;
}
