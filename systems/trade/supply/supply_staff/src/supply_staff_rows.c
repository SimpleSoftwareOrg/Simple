#include <stdbool.h>
#include <string.h>

#include "systems/trade/supply/supply_staff/src/supply_staff_part.h"

static uint32_t row_at(const supply_staff_book *book, uint16_t event, uint8_t position, uint8_t slot) {
    uint32_t count = book->row_count < SUPPLY_STAFF_ROWS ? book->row_count : SUPPLY_STAFF_ROWS;
    for (uint32_t index = 0; index < count; index++) {
        const supply_staff_row *row = &book->rows[index];
        if (row->event == event + 1u && row->position == position && row->slot == slot) return index;
    }
    return SUPPLY_STAFF_ROWS;
}

void supply_staff_book_on_row_set(supply_staff_book *book, const ev_head *head, const staff_shift_row *event) {
    uint16_t index = event->position != 0 && event->slot != 0 ? supply_staff_claim(book, event->event) : SUPPLY_STAFF_NOT_FOUND;
    uint32_t place;
    (void)head;
    if (index == SUPPLY_STAFF_NOT_FOUND) {
        supply_staff_count(&book->unapplied);
        return;
    }
    place = row_at(book, index, event->position, event->slot);
    if (place == SUPPLY_STAFF_ROWS && book->row_count >= SUPPLY_STAFF_ROWS) {
        supply_staff_count(&book->unapplied);
        return;
    }
    if (place == SUPPLY_STAFF_ROWS) {
        place = book->row_count;
        book->row_count++;
    }
    book->rows[place] = (supply_staff_row){.event = (index + 1u) & UINT16_MAX, .position = event->position,
                                           .slot = event->slot, .pay_cents = event->pay_cents};
}

void supply_staff_book_on_row_dropped(supply_staff_book *book, const ev_head *head, const staff_row_drop *event) {
    uint16_t index = supply_staff_find(book, event->event);
    uint32_t place = index == SUPPLY_STAFF_NOT_FOUND ? SUPPLY_STAFF_ROWS : row_at(book, index, event->position, event->slot);
    (void)head;
    if (place == SUPPLY_STAFF_ROWS) return;
    book->row_count--;
    book->rows[place] = book->rows[book->row_count];
    memset(&book->rows[book->row_count], 0, sizeof book->rows[0]);
}

static void add_pay(supply_staff_pay *pay, int32_t cents) {
    pay->cents += cents;
    pay->shifts++;
}

static bool on_night(const supply_staff_book *book, uint16_t event, int32_t night) {
    const supply_staff_event *found = event == 0 || event > SUPPLY_STAFF_EVENTS ? NULL : &book->events[event - 1u];
    return found != NULL && found->removed == 0 && found->night == night;
}

supply_staff_pay supply_staff_pay_on(const supply_staff_book *book, int32_t night) {
    supply_staff_pay pay = {0};
    uint32_t count = book->row_count < SUPPLY_STAFF_ROWS ? book->row_count : SUPPLY_STAFF_ROWS;
    uint32_t events = book->event_count < SUPPLY_STAFF_EVENTS ? book->event_count : SUPPLY_STAFF_EVENTS;
    for (uint32_t index = 0; index < count; index++) {
        if (on_night(book, book->rows[index].event, night)) add_pay(&pay, book->rows[index].pay_cents);
    }
    for (uint32_t index = 0; index < events; index++) {
        if (book->events[index].removed == 0 && book->events[index].night == night) pay.events++;
    }
    return pay;
}
