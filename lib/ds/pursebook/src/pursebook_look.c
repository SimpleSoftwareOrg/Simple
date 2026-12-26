#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"

uint32_t pursebook_slot(const pursebook *book, uint64_t purse) {
    for (uint32_t slot = 0; slot < book->purse_count; slot++) {
        if (book->purses[slot].purse == purse) return slot;
    }
    return PURSEBOOK_NONE;
}

uint64_t pursebook_plus(uint64_t left, uint64_t right) {
    return right > UINT64_MAX - left ? UINT64_MAX : left + right;
}

uint64_t pursebook_parent_of(const pursebook *book, uint64_t purse) {
    uint32_t slot = pursebook_slot(book, purse);
    return slot == PURSEBOOK_NONE ? 0 : book->purses[slot].parent;
}

bool pursebook_is_live(const pursebook_run *run) {
    return run->run != 0 && run->ended == 0;
}

static uint64_t left_of(const pursebook_run *run) {
    uint64_t spent = pursebook_plus(run->own.earlier, run->own.now);
    return spent > run->most ? 0 : run->most - spent;
}

static uint64_t reserved_in(const pursebook *book, uint64_t purse) {
    uint64_t reserved = 0;
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) {
        const pursebook_run *run = &book->runs[row];
        if (!pursebook_is_live(run)) continue;
        if (run->purse == purse || pursebook_parent_of(book, run->purse) == purse) reserved = pursebook_plus(reserved, left_of(run));
    }
    return reserved;
}

static pursebook_state state_of(const pursebook_purse *purse, const pursebook_view *view) {
    if (purse->overrun != 0) return PURSEBOOK_ABOVE_RESERVATION;
    return pursebook_plus(view->used, view->reserved) > view->limit ? PURSEBOOK_ABOVE_LIMIT : PURSEBOOK_OPEN;
}

static pursebook_view own_view(const pursebook *book, uint32_t slot, uint64_t time_s) {
    const pursebook_purse *purse = &book->purses[slot];
    pursebook_view view = {.limit = purse->limit, .used = purse->used, .reserved = reserved_in(book, purse->purse)};
    if (purse->period == PURSEBOOK_MONTH && pursebook_month_of(time_s) > book->month) view.used = 0;
    view.state = state_of(purse, &view);
    if (view.state == PURSEBOOK_OPEN) view.own_room = view.limit - view.used - view.reserved;
    view.room = view.own_room;
    return view;
}

pursebook_view pursebook_look(const pursebook *book, uint64_t purse, uint64_t time_s) {
    uint32_t slot = pursebook_slot(book, purse);
    pursebook_view view;
    pursebook_view above;
    if (slot == PURSEBOOK_NONE) return (pursebook_view){.state = PURSEBOOK_UNKNOWN};
    view = own_view(book, slot, time_s);
    if (book->purses[slot].parent == 0) return view;
    above = own_view(book, pursebook_slot(book, book->purses[slot].parent), time_s);
    if (above.own_room < view.room) view.room = above.own_room;
    if (view.state == PURSEBOOK_OPEN && above.state != PURSEBOOK_OPEN) view.state = PURSEBOOK_PARENT_CLOSED;
    return view;
}

bool pursebook_is_open(const pursebook *book, uint64_t purse) {
    return pursebook_look(book, purse, 0).state == PURSEBOOK_OPEN;
}
