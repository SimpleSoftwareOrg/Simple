#include "systems/trade/mix/mix_backfill/src/mix_backfill_part.h"

int32_t mix_backfill_nights_in(int32_t first, int32_t last) {
    if (first < MIX_NIGHT_MIN || last > MIX_NIGHT_MAX || first > last) return 0;
    if (last - first >= MIX_BACKFILL_NIGHTS_MAX) return 0;
    return last - first + 1;
}

void mix_backfill_book_on_wanted(mix_backfill_book *book, const ev_head *head, const mix_backfill_wanted *event) {
    if (mix_backfill_nights_in(event->from_night, event->to_night) == 0) return;
    book->from_night = event->from_night;
    book->to_night = event->to_night;
    book->asked_us = head->time_us;
    if (book->requests < UINT32_MAX) book->requests++;
}
