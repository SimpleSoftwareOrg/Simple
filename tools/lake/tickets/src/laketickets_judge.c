#include "tools/lake/tickets/src/laketickets_internal.h"

static void judge_parent(laketickets_row *row) {
    if (!row->has_parent) return;
    if (row->parent.state == LAKETICKETS_CLOSED) row->look |= LAKETICKETS_PARENT_CLOSED;
    if (row->parent.state == LAKETICKETS_MISSING) row->look |= LAKETICKETS_PARENT_MISSING;
    if (row->parent.state == LAKETICKETS_NOT_GIVEN) row->look |= LAKETICKETS_PARENT_NOT_GIVEN;
}

static bool judge_waits(const laketickets_book *book, laketickets_row *row) {
    bool waits = false;
    for (uint32_t index = 0; index < row->tie_count; index++) {
        const laketickets_tie *tie = &book->ties[row->first_tie + index];
        if (tie->is_child) continue;
        waits = true;
        if (tie->state == LAKETICKETS_MISSING) row->look |= LAKETICKETS_ORDER_MISSING;
        if (tie->state == LAKETICKETS_NOT_GIVEN) row->look |= LAKETICKETS_ORDER_NOT_GIVEN;
    }
    return waits;
}

static laketickets_future future_of(const laketickets_row *row, bool is_work) {
    if (row->look != 0) return LAKETICKETS_LOOK;
    if (!is_work) return LAKETICKETS_NOTE;
    if (row->has_parent) return LAKETICKETS_PART;
    return row->is_main ? LAKETICKETS_TREE : LAKETICKETS_TASK;
}

static bool has_work(const laketickets_row *row, bool waits) {
    return row->has_parent || row->is_main || waits || row->has_goal || row->has_done;
}

void laketickets_judge(const laketickets_book *book, laketickets_row *row) {
    bool is_work = has_work(row, judge_waits(book, row));
    bool readable = (row->look & (LAKETICKETS_UNREADABLE | LAKETICKETS_TOO_LONG)) == 0;
    judge_parent(row);
    if (is_work && readable) {
        if (!row->has_goal) row->look |= LAKETICKETS_NO_GOAL;
        if (!row->has_done && !row->is_main) row->look |= LAKETICKETS_NO_DONE;
    }
    row->becomes = future_of(row, is_work);
}
