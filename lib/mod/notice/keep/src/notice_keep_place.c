#include <string.h>

#include "lib/mod/notice/keep/src/notice_keep_inner.h"

enum { SECOND_MICROS = 1000000 };

static uint32_t newest_time(const notice_book *book) {
    uint32_t newest = 1;
    for (uint32_t place = 0; notice_book_next(book, &place); place++) {
        const notice_row *row = &book->rows[place];
        if (row->changed_s > newest) newest = row->changed_s;
        if (row->closed_s > newest) newest = row->closed_s;
    }
    return newest;
}

uint32_t notice_keep_now(const notice_book *book, const ev_head *head) {
    int64_t seconds = head->time_us / SECOND_MICROS;
    if (seconds < 1) return newest_time(book);
    return seconds > UINT32_MAX ? UINT32_MAX : seconds & UINT32_MAX;
}

uint32_t notice_keep_age(uint32_t now_s, uint32_t then_s) {
    return now_s > then_s ? now_s - then_s : 0;
}

bool notice_keep_is_old_news(const notice_row *row, uint32_t now_s) {
    return row->how == 0 && row->kept.level == NOTICE_NEWS && notice_keep_age(now_s, row->changed_s) >= NOTICE_KEEP_NEWS_S;
}

bool notice_keep_holds_place(const notice_row *row, uint32_t now_s) {
    return row->how == 0 && !notice_keep_is_old_news(row, now_s);
}

uint32_t notice_keep_held(const notice_book *book, uint16_t full_kind, uint32_t now_s) {
    uint32_t held = 0;
    for (uint32_t place = 0; notice_book_next(book, &place); place++) {
        const notice_row *row = &book->rows[place];
        if (row->kept.raise.kind != full_kind && notice_keep_holds_place(row, now_s)) held++;
    }
    return held;
}

uint32_t notice_keep_oldest_news(const notice_book *book, uint32_t now_s) {
    uint32_t found = NOTICE_BOOK_NONE;
    for (uint32_t place = 0; notice_book_next(book, &place); place++) {
        const notice_row *row = &book->rows[place];
        if (!notice_keep_is_old_news(row, now_s)) continue;
        if (found == NOTICE_BOOK_NONE || row->changed_s < book->rows[found].changed_s) found = place;
    }
    return found;
}

static bool closed_earlier(const notice_row *row, const notice_row *other) {
    if (row->closed_s != other->closed_s) return row->closed_s < other->closed_s;
    return row->kept.number < other->kept.number;
}

uint32_t notice_keep_next_place(const notice_book *book) {
    uint32_t found = NOTICE_BOOK_NONE;
    for (uint32_t place = 0; place < NOTICE_BOOK_ROWS; place++) {
        const notice_row *row = &book->rows[place];
        if (row->kept.number == 0) return place;
        if (row->how == 0) continue;
        if (found == NOTICE_BOOK_NONE || closed_earlier(row, &book->rows[found])) found = place;
    }
    return found;
}

void notice_keep_drop_over(notice_book *book, uint32_t now_s, uint64_t but_number) {
    for (uint32_t place = 0; notice_book_next(book, &place); place++) {
        notice_row *row = &book->rows[place];
        if (row->how == 0 || row->kept.number == but_number) continue;
        if (notice_keep_age(now_s, row->closed_s) < NOTICE_KEEP_CLOSED_S) continue;
        memset(row, 0, sizeof *row);
        memset(book->texts[place], 0, sizeof book->texts[place]);
    }
}
