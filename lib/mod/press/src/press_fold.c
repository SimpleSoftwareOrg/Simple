#include <stdint.h>
#include <string.h>

#include "lib/mod/press/src/press_glue.h"

static uint32_t press_pick_slot(const press_book *book) {
    uint32_t oldest = PRESS_BOOK_MAX;
    for (uint32_t index = 0; index < book->book_cap; index++) {
        const press_row *row = &book->rows[index];
        if (row->born == 0u) return index;
        if (row->outcome == 0u) continue;
        if (oldest == PRESS_BOOK_MAX || row->born < book->rows[oldest].born) oldest = index;
    }
    return oldest;
}

static void press_close_row(press_book *book, press_row *row, uint8_t outcome) {
    row->outcome = outcome;
    row->left_s = 0u;
    row->fresh = 0u;
    if (book->open_count > 0u) book->open_count--;
}

static void press_write_row(press_book *book, press_row *row, const press_asked *event) {
    if (row->born == 0u) book->used_count++;
    memset(row, 0, sizeof *row);
    memcpy(row->number, event->number, PRESS_NUMBER_BYTES);
    row->conn = event->conn;
    book->next_order++;
    row->born = book->next_order;
    row->person = event->person;
    row->left_s = book->timeout_s;
    row->fresh = 1u;
    book->open_count++;
}

void press_book_on_asked(press_book *state, const ev_head *head, const press_asked *event, ev_bytes tail) {
    uint32_t slot;
    (void)head;
    if (!press_book_configured(state) || !press_asked_sound(event, tail.bytes, tail.len)) return;
    if (state->open_count >= state->open_cap || state->next_order == UINT64_MAX) return;
    if (press_taken(state, event)) return;
    slot = press_pick_slot(state);
    if (slot >= state->book_cap) return;
    press_write_row(state, &state->rows[slot], event);
}

void press_book_on_answered(press_book *state, const ev_head *head, const press_answered *event) {
    uint32_t slot;
    press_row *row;
    (void)head;
    if (!press_book_configured(state) || !press_answered_sound(event)) return;
    slot = press_find_number(state, event->number);
    if (slot >= state->book_cap) return;
    row = &state->rows[slot];
    if (row->conn != event->conn || row->outcome != 0u) return;
    press_close_row(state, row, event->outcome);
}

static uint32_t press_left_after(uint32_t left_s, uint32_t missed) {
    if (missed >= left_s) return 0u;
    return left_s - missed - 1u;
}

void press_book_on_tick(press_book *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    if (!press_book_configured(state)) return;
    for (uint32_t index = 0; index < state->book_cap; index++) {
        press_row *row = &state->rows[index];
        if (row->born == 0u || row->outcome != 0u) continue;
        if (row->fresh != 0u) row->fresh = 0u;
        else row->left_s = press_left_after(row->left_s, event->missed);
    }
}

void press_book_on_started(press_book *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    if (!press_book_configured(state)) return;
    for (uint32_t index = 0; index < state->book_cap; index++) {
        press_row *row = &state->rows[index];
        if (row->born != 0u && row->outcome == 0u) press_close_row(state, row, PRESS_OUTCOME_NOT_KNOWN);
    }
}
