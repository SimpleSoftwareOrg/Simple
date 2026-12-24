#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"
#include "lib/fmt/eutime/eutime.h"

int32_t pursebook_month_of(uint64_t time_s) {
    uint64_t days = time_s / PURSEBOOK_DAY_S;
    int32_t day = days & UINT16_MAX;
    return days > UINT16_MAX ? 0 : eutime_month_first(day);
}

static void turn_share(const pursebook *book, uint64_t purse, pursebook_share *share) {
    uint32_t slot = pursebook_slot(book, purse);
    if (slot == PURSEBOOK_NONE || book->purses[slot].period != PURSEBOOK_MONTH) return;
    share->earlier = pursebook_plus(share->earlier, share->now);
    share->now = 0;
}

void pursebook_turn(pursebook *book, uint64_t time_s) {
    int32_t month = pursebook_month_of(time_s);
    if (month <= book->month) return;
    book->month = month;
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) {
        pursebook_run *run = &book->runs[row];
        turn_share(book, run->purse, &run->own);
        turn_share(book, pursebook_parent_of(book, run->purse), &run->above);
    }
    for (uint32_t slot = 0; slot < book->purse_count; slot++) {
        if (book->purses[slot].period == PURSEBOOK_MONTH) book->purses[slot].used = 0;
    }
}
