#include <string.h>

#include "systems/front/shared/watchbook/src/watchbook_internal.h"

enum { WATCHBOOK_OVER_OF_BEGINS = 13, WATCHBOOK_OF_BEGINS = 16 };

static void watchbook_not_applied(watchbook_state *book) {
    if (book->unapplied < UINT32_MAX) book->unapplied++;
}

static uint32_t watchbook_place(const watchbook_state *book, uint8_t rule, core_str_t subject) {
    for (uint32_t place = 0; place < book->open_count && place < WATCHBOOK_OPEN; place++) {
        const watchbook_row *row = &book->open[place];
        if (row->rule == rule && core_str_eq(watchbook_subject(row), subject)) return place;
    }
    return WATCHBOOK_OPEN;
}

static core_str_t watchbook_tail(ev_bytes tail) {
    return (core_str_t){.ptr = (const char *)tail.bytes, .len = tail.len};
}

void watchbook_book_on_watch_began(watchbook_state *book, const ev_head *head, const notify_watch *event, ev_bytes tail) {
    watchbook_row *row;
    if (!notify_watch_valid(event, tail.len) || watchbook_full(book) ||
        watchbook_place(book, event->rule, watchbook_tail(tail)) < WATCHBOOK_OPEN) {
        watchbook_not_applied(book);
        return;
    }
    row = &book->open[book->open_count];
    book->open_count++;
    *row = (watchbook_row){.began_us = head->time_us, .value = event->value, .limit = event->limit, .rule = event->rule,
                           .subject_bytes = event->subject_bytes & UINT8_MAX};
    memcpy(row->program, event->program, sizeof row->program);
    if (tail.len > 0u) memcpy(row->subject, tail.bytes, tail.len);
}

static void watchbook_close(watchbook_state *book, uint32_t place) {
    book->open_count--;
    memmove(&book->open[place], &book->open[place + 1u], (size_t)(book->open_count - place) * sizeof book->open[0]);
    memset(&book->open[book->open_count], 0, sizeof book->open[0]);
}

static void watchbook_keep_past(watchbook_state *book, const watchbook_row *row) {
    memmove(&book->past[1], &book->past[0], sizeof book->past - sizeof book->past[0]);
    book->past[0] = *row;
    if (book->past_count < WATCHBOOK_PAST) book->past_count++;
}

void watchbook_book_on_watch_over(watchbook_state *book, const ev_head *head, const notify_watch *event, ev_bytes tail) {
    uint32_t place = WATCHBOOK_OPEN;
    if (notify_watch_valid(event, tail.len)) place = watchbook_place(book, event->rule, watchbook_tail(tail));
    if (place >= WATCHBOOK_OPEN) {
        watchbook_not_applied(book);
        return;
    }
    book->open[place].over_us = head->time_us;
    book->open[place].over_value = event->value;
    watchbook_keep_past(book, &book->open[place]);
    watchbook_close(book, place);
}

const watchbook_row *watchbook_find(const watchbook_state *book, uint8_t rule, core_str_t subject) {
    return book == NULL ? NULL : watchbook_open_at(book, watchbook_place(book, rule, subject));
}

const watchbook_row *watchbook_open_at(const watchbook_state *book, uint32_t place) {
    if (book == NULL || place >= WATCHBOOK_OPEN || place >= book->open_count) return NULL;
    return &book->open[place];
}

const watchbook_row *watchbook_past_at(const watchbook_state *book, uint32_t back) {
    if (book == NULL || back >= WATCHBOOK_PAST || back >= book->past_count) return NULL;
    return &book->past[back];
}

bool watchbook_full(const watchbook_state *book) {
    return book == NULL || book->open_count >= WATCHBOOK_OPEN;
}

core_str_t watchbook_subject(const watchbook_row *row) {
    if (row == NULL || row->subject_bytes > NOTIFY_WATCH_SUBJECT_MAX) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = row->subject, .len = row->subject_bytes};
}

int64_t watchbook_growth_over(int64_t begins) { return begins / WATCHBOOK_OF_BEGINS * WATCHBOOK_OVER_OF_BEGINS; }

bool watchbook_growth_usual(const watchbook_row *row) {
    return row->rule == NOTIFY_WATCH_GROWTH && row->over_us != 0 && row->over_value >= watchbook_growth_over(row->limit);
}
