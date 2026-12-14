#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/trade/mix/mix_sold/src/mix_sold_part.h"

enum { MICROS_PER_SECOND = 1000000 };

static uint32_t slot_of(int32_t night) {
    uint32_t bits;
    memcpy(&bits, &night, sizeof bits);
    return bits % MIX_SOLD_NIGHTS;
}

static int64_t final_at(int32_t night) {
    return eutime_night_start_utc(night + 1, MIX_SALES_UTC_OFFSET_S);
}

const mix_sold_night *mix_sold_night_of(const mix_sold_book *book, int32_t night) {
    const mix_sold_night *found;
    if (book == NULL || night == 0) return NULL;
    found = &book->nights[slot_of(night)];
    return found->night == night ? found : NULL;
}

int64_t mix_sold_due_s(const mix_sold_night *slot) {
    int64_t due = INT64_MAX;
    if (slot == NULL || slot->night == 0) return due;
    if (slot->pending != 0) return slot->sent_s + MIX_SOLD_QUIET_S;
    if (slot->final_sent == 0) due = final_at(slot->night);
    return due;
}

void mix_sold_book_on_lines(mix_sold_book *book, const ev_head *head, const mix_put_receipt_lines *event, ev_bytes tail) {
    mix_sold_night *slot = &book->nights[slot_of(event->night)];
    (void)tail;
    if (slot->night != event->night) {
        if (slot->pending != 0 && book->dropped < UINT32_MAX) book->dropped++;
        memset(slot, 0, sizeof *slot);
        slot->night = event->night;
    }
    (void)head;
    slot->pending = 1;
}

void mix_sold_book_on_night_sold(mix_sold_book *book, const ev_head *head, const mix_night_sold *event, ev_bytes tail) {
    mix_sold_night *slot = &book->nights[slot_of(event->night)];
    (void)tail;
    if (slot->night != event->night) return;
    slot->pending = 0;
    slot->sent_s = ev_time_known(head) ? head->time_us / MICROS_PER_SECOND : 0;
    if (event->final != 0) slot->final_sent = 1;
    if (book->sent < UINT32_MAX) book->sent++;
}

void mix_sold_book_on_started(mix_sold_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void mix_sold_book_on_clock_tick(mix_sold_book *book, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void mix_sold_book_on_clock_wake(mix_sold_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

bool mix_sold_pick_due(const mix_sold_book *book, int64_t now_s, mix_sold_pick *pick) {
    int64_t least = INT64_MAX;
    for (uint32_t index = 0; index < MIX_SOLD_NIGHTS; index++) {
        int64_t due = mix_sold_due_s(&book->nights[index]);
        if (due > now_s || due >= least) continue;
        least = due;
        pick->night = book->nights[index].night;
        pick->final = now_s >= final_at(pick->night) ? 1 : 0;
    }
    return least != INT64_MAX;
}

clockwake_need mix_sold_need(const mix_sold_book *book, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    int64_t least = INT64_MAX;
    if (book == NULL) return none;
    for (uint32_t index = 0; index < MIX_SOLD_NIGHTS; index++) {
        int64_t due = mix_sold_due_s(&book->nights[index]);
        if (due < least) least = due;
    }
    if (least == INT64_MAX) return none;
    if (time_us == INT64_MIN) return clockwake_data(0, false);
    return clockwake_data(least - time_us / MICROS_PER_SECOND, true);
}

clockwake_need mix_sold_need_view(const ev_view *view, int64_t time_us) {
    return mix_sold_need(mix_sold_read_sold(view), time_us);
}

const clockwake_probe mix_sold_clock_probe = {.selector = "mix.sold", .wake_offset = offsetof(mix_sold_book, wake_s),
                                              .need = mix_sold_need_view};
