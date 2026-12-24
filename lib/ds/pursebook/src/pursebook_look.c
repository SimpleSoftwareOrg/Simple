#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"
#include "lib/fmt/eutime/eutime.h"

enum { DAY_S = 86400 };

int32_t pursebook_month_of(uint64_t time_s) {
    uint64_t days = time_s / DAY_S;
    int32_t day = days & UINT16_MAX;
    return days > UINT16_MAX ? 0 : eutime_month_first(day);
}

void pursebook_turn(pursebook *book, uint64_t time_s) {
    int32_t month = pursebook_month_of(time_s);
    if (month <= book->month) return;
    book->month = month;
    for (uint32_t slot = 0; slot < book->purse_count; slot++) {
        if (book->purses[slot].period == PURSEBOOK_MONTH) book->purses[slot].used = 0;
    }
}

uint32_t pursebook_slot(const pursebook *book, uint64_t purse) {
    for (uint32_t slot = 0; slot < book->purse_count; slot++) {
        if (book->purses[slot].purse == purse) return slot;
    }
    return PURSEBOOK_NONE;
}

static pursebook_state state_of(const pursebook_purse *purse, uint64_t used) {
    if (purse->overrun != 0) return PURSEBOOK_ABOVE_RESERVATION;
    if (used > purse->limit || purse->reserved > purse->limit - used) return PURSEBOOK_ABOVE_LIMIT;
    return PURSEBOOK_OPEN;
}

static pursebook_view own_view(const pursebook *book, uint32_t slot, uint64_t time_s) {
    const pursebook_purse *purse = &book->purses[slot];
    pursebook_view view = {.limit = purse->limit, .used = purse->used, .reserved = purse->reserved};
    if (purse->period == PURSEBOOK_MONTH && pursebook_month_of(time_s) > book->month) view.used = 0;
    view.state = state_of(purse, view.used);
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
    return view;
}
