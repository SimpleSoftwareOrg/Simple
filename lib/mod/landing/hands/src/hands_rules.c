#include <stddef.h>

#include "lib/mod/landing/hands/src/hands_part.h"

enum { ORDER_PLACE = 4096 };

static const uint64_t run_ids_from = 4611686018427387904u;

uint64_t hands_run_id(const hands_order *row) {
    return run_ids_from | (row->order * ORDER_PLACE) | row->tries % ORDER_PLACE;
}

uint32_t hands_wait_s(uint32_t tries) {
    uint32_t wait = HANDS_WAIT_LEAST_S;
    for (uint32_t count = 1; count < tries && wait < HANDS_WAIT_MOST_S; count++) wait += wait;
    return wait < HANDS_WAIT_MOST_S ? wait : HANDS_WAIT_MOST_S;
}

static uint32_t left(const hands_order *row, int64_t time_us) {
    if (row->state == HANDS_IS_WRITTEN) return clockwake_left(row->until_s, HANDS_WRITE_MOST_S, time_us);
    return row->state == HANDS_WAITS ? clockwake_left(row->until_s, HANDS_WAIT_MOST_S, time_us) : 0;
}

bool hands_is_ready(const hands_order *row, int64_t time_us) {
    return row->state == HANDS_WAITS && left(row, time_us) == 0;
}

bool hands_is_overdue(const hands_order *row, int64_t time_us) {
    if (row->state == HANDS_IS_NEW || row->state == HANDS_HAS_ENDED) return true;
    return row->state == HANDS_IS_WRITTEN && left(row, time_us) == 0;
}

bool hands_begins_to_hang(const hands_order *row, uint32_t at_s) {
    if (row->state != HANDS_RUNS || row->seen_at_s == 0) return false;
    return at_s >= row->seen_at_s && at_s - row->seen_at_s + 1 >= HANDS_HANGS_S;
}

static bool project_is_busy(const hands_desk *desk, uint32_t project) {
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        if (desk->orders[index].state >= HANDS_RUNS && desk->orders[index].project == project) return true;
    }
    return false;
}

static bool goes_before(const hands_order *one, const hands_order *other) {
    if (other == NULL) return true;
    return one->form == other->form ? one->order < other->order : one->form == HANDS_MOVE;
}

const hands_order *hands_next(const hands_desk *desk, uint32_t project, int64_t time_us) {
    const hands_order *first = NULL;
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        const hands_order *row = &desk->orders[index];
        if (!hands_is_ready(row, time_us) || (project != 0 && row->project != project)) continue;
        if (project_is_busy(desk, row->project)) continue;
        if (goes_before(row, first)) first = row;
    }
    return first;
}

static clockwake_need need_of_run(const hands_order *row) {
    if (row->seen_at_s == hands_lost_its_process) return (clockwake_need){.seconds = 1};
    return row->seen_at_s == hands_was_told_to_hang ? (clockwake_need){0} : clockwake_data(HANDS_LOOK_S, true);
}

static clockwake_need need_of(const hands_desk *desk, const hands_order *row, int64_t time_us) {
    if (row->state == HANDS_FREE || row->state == HANDS_HAS_ENDED) return (clockwake_need){0};
    if (row->state == HANDS_RUNS) return need_of_run(row);
    if (row->state == HANDS_WAITS && project_is_busy(desk, row->project)) return (clockwake_need){0};
    uint32_t wait = left(row, time_us);
    return wait == 0 ? (clockwake_need){.seconds = 1} : clockwake_data(wait, true);
}

clockwake_need hands_need(const hands_desk *desk, int64_t time_us) {
    clockwake_need need = {.seconds = desk->late[0].order != 0 ? 1 : 0};
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        need = clockwake_least(need, need_of(desk, &desk->orders[index], time_us));
    }
    return need;
}

static clockwake_need need_of_view(const ev_view *view, int64_t time_us) {
    const hands_book *book = hands_read_book(view);
    return book == NULL ? (clockwake_need){0} : hands_need(&book->desk, time_us);
}

const clockwake_probe hands_clock_probe = {
    .selector = "landing.hands", .wake_offset = offsetof(hands_state, book.desk.wake_s), .need = need_of_view,
};
