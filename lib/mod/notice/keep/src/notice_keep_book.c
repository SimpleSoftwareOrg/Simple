#include <string.h>

#include "lib/mod/notice/keep/src/keep_glue.h"
#include "lib/mod/notice/keep/src/notice_keep_inner.h"

static uint32_t place_of(notice_book *book, uint64_t number, uint32_t now_s) {
    uint32_t place = notice_book_by_number(book, number);
    notice_keep_drop_over(book, now_s, number);
    return place != NOTICE_BOOK_NONE ? place : notice_keep_next_place(book);
}

static void write_texts(unsigned char *texts, ev_bytes tail) {
    uint32_t bytes = tail.len < NOTICE_TAIL_MOST ? tail.len : NOTICE_TAIL_MOST;
    memset(texts, 0, NOTICE_TAIL_MOST);
    if (bytes > 0) memcpy(texts, tail.bytes, bytes);
}

void keep_book_on_kept(notice_book *state, const ev_head *head, const notice_kept *event, ev_bytes tail) {
    uint32_t now_s = notice_keep_now(state, head);
    uint32_t place = place_of(state, event->number, now_s);
    uint8_t step = event->step;
    notice_row *row;
    if (place == NOTICE_BOOK_NONE) return;
    row = &state->rows[place];
    if (row->kept.number == event->number && row->how == 0) {
        step = row->kept.step;
    } else {
        memset(row, 0, sizeof *row);
        row->step_since_s = now_s;
    }
    row->kept = *event;
    row->kept.step = step;
    row->changed_s = now_s;
    write_texts(state->texts[place], tail);
    if (event->number > state->last_number) state->last_number = event->number;
}

static notice_row *open_row(notice_book *book, uint64_t number) {
    uint32_t place = notice_book_by_number(book, number);
    if (place == NOTICE_BOOK_NONE || book->rows[place].how != 0) return NULL;
    return &book->rows[place];
}

void keep_book_on_closed(notice_book *state, const ev_head *head, const notice_closed *event) {
    notice_row *row = open_row(state, event->number);
    if (row == NULL) return;
    row->closed_s = notice_keep_now(state, head);
    row->by_person = event->person;
    row->how = event->how;
}

void keep_book_on_answered(notice_book *state, const ev_head *head, const notice_answered *event) {
    notice_row *row = open_row(state, event->number);
    (void)head;
    if (row == NULL) return;
    row->answered_change = event->change;
    if (event->choice == 0) return;
    row->choice = event->choice;
    row->way = event->way;
}

void keep_book_on_handed(notice_book *state, const ev_head *head, const notice_handed *event) {
    notice_row *row = open_row(state, event->number);
    if (row == NULL) return;
    row->kept.step = event->step;
    row->to_whom = event->to_whom;
    row->step_since_s = notice_keep_now(state, head);
    row->step_until_s = event->until_s;
}

static bool later_allowed(const notice_row *row, uint32_t until_s, uint32_t now_s) {
    uint32_t end_s = row->kept.raise.until_s;
    if (until_s <= now_s || until_s - now_s > NOTICE_KEEP_LATER_S) return false;
    return end_s == 0 || until_s <= end_s;
}

static notice_put_off *put_off_place(notice_row *row, uint32_t person, uint32_t now_s) {
    notice_put_off *found = NULL;
    for (uint32_t index = 0; index < NOTICE_BOOK_PUT_OFF_MOST; index++) {
        notice_put_off *one = &row->put_off[index];
        if (one->person == person) return one;
        if (found == NULL && (one->person == 0 || one->until_s <= now_s)) found = one;
    }
    return found;
}

void keep_book_on_later(notice_book *state, const ev_head *head, const notice_later *event) {
    uint32_t now_s = notice_keep_now(state, head);
    notice_row *row = open_row(state, event->number);
    notice_put_off *place;
    if (row == NULL || !later_allowed(row, event->until_s, now_s)) return;
    place = put_off_place(row, event->person, now_s);
    if (place != NULL) *place = (notice_put_off){.person = event->person, .until_s = event->until_s};
}
