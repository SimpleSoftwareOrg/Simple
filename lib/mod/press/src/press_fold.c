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
    row->end_s = 0u;
    if (book->open_count > 0u) book->open_count--;
}

static press_wanted press_wanted_of(const press_asked *event, ev_bytes tail) {
    return (press_wanted){.number = event->number, .shown = event->shown, .args = tail.bytes, .args_bytes = tail.len,
                          .person = event->person, .family = event->family, .action = event->action};
}

static void press_write_row(press_book *book, press_row *row, const press_asked *event, int64_t time_us) {
    if (row->born == 0u) book->used_count++;
    memset(row, 0, sizeof *row);
    memcpy(row->number, event->number, PRESS_NUMBER_BYTES);
    row->conn = event->conn;
    book->next_order++;
    row->born = book->next_order;
    row->person = event->person;
    row->family = event->family;
    row->action = event->action;
    row->end_s = clockwake_end(time_us, book->timeout_s);
    book->open_count++;
}

static void press_keep_args(press_row *row, ev_bytes tail) {
    if (tail.len > PRESS_ROW_ARGS_BYTES) {
        row->args_left_out = 1u;
        return;
    }
    row->args_bytes = tail.len & UINT16_MAX;
    if (tail.len > 0u) memcpy(row->args, tail.bytes, tail.len);
}

void press_book_on_asked(press_book *state, const ev_head *head, const press_asked *event, ev_bytes tail) {
    const press_wanted wanted = press_wanted_of(event, tail);
    uint32_t slot;
    if (!press_book_configured(state) || !press_asked_sound(event, tail.bytes, tail.len)) return;
    if (state->open_count >= state->open_cap || state->next_order == UINT64_MAX) return;
    if (press_taken(state, event)) return;
    slot = press_pick_slot(state);
    if (slot >= state->book_cap) return;
    press_write_row(state, &state->rows[slot], event, head->time_us);
    press_mark_of(state->rows[slot].mark, &wanted);
    press_keep_args(&state->rows[slot], tail);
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

void press_book_on_tick(press_book *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
}

void press_book_on_wake(press_book *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void press_book_on_started(press_book *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
    if (!press_book_configured(state)) return;
    for (uint32_t index = 0; index < state->book_cap; index++) {
        press_row *row = &state->rows[index];
        if (row->born != 0u && row->outcome == 0u) press_close_row(state, row, PRESS_OUTCOME_NOT_KNOWN);
    }
}
