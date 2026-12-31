#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/trade/supply/supply_staff/src/supply_staff_part.h"

static uint32_t row_at(const supply_staff_book *book, uint16_t event, uint8_t position, uint8_t slot) {
    uint32_t count = book->row_count < SUPPLY_STAFF_ROWS ? book->row_count : SUPPLY_STAFF_ROWS;
    for (uint32_t index = 0; index < count; index++) {
        const supply_staff_row *row = &book->rows[index];
        if (row->event == event + 1u && row->position == position && row->slot == slot) return index;
    }
    return SUPPLY_STAFF_ROWS;
}

static supply_staff_row *newer_row(supply_staff_book *book, const ev_head *head, const uint8_t identity[SUPPLY_STAFF_ID_BYTES],
                                   const uint8_t place[2]) {
    uint16_t index = place[0] != 0 && place[1] != 0 ? supply_staff_claim(book, identity) : SUPPLY_STAFF_NOT_FOUND;
    uint32_t found = index == SUPPLY_STAFF_NOT_FOUND ? SUPPLY_STAFF_ROWS : row_at(book, index, place[0], place[1]);
    if (index == SUPPLY_STAFF_NOT_FOUND || (found == SUPPLY_STAFF_ROWS && book->row_count >= SUPPLY_STAFF_ROWS)) {
        supply_staff_count(&book->unapplied);
        if (index != SUPPLY_STAFF_NOT_FOUND) book->events[index].rows_missed = 1;
        return NULL;
    }
    if (found == SUPPLY_STAFF_ROWS) {
        found = book->row_count;
        book->row_count++;
        book->rows[found] = (supply_staff_row){.time_us = INT64_MIN, .event = core_at_most_u16(index + 1u, SUPPLY_STAFF_EVENTS),
                                               .position = place[0], .slot = place[1]};
    }
    if (head->time_us < book->rows[found].time_us) return NULL;
    book->rows[found].time_us = head->time_us;
    return &book->rows[found];
}

void supply_staff_book_on_row_set(supply_staff_book *book, const ev_head *head, const staff_shift_row *event) {
    const uint8_t place[2] = {event->position, event->slot};
    supply_staff_row *row = newer_row(book, head, event->event, place);
    if (row == NULL) return;
    if ((event->flags & STAFF_ROW_REMOVED) != 0 || event->person == 0) {
        row->pay_cents = 0;
        row->dropped = 1;
        return;
    }
    row->pay_cents = event->pay_cents;
    row->dropped = 0;
}

void supply_staff_book_on_row_dropped(supply_staff_book *book, const ev_head *head, const staff_row_drop *event) {
    const uint8_t place[2] = {event->position, event->slot};
    supply_staff_row *row = newer_row(book, head, event->event, place);
    if (row == NULL) return;
    row->pay_cents = 0;
    row->dropped = 1;
}

static void add_pay(supply_staff_pay *pay, int32_t cents) {
    pay->shifts++;
    if (cents < 0) {
        pay->no_pay++;
        return;
    }
    pay->cents += cents;
}

static bool on_night(const supply_staff_book *book, uint16_t event, int32_t night) {
    const supply_staff_event *found = event == 0 || event > SUPPLY_STAFF_EVENTS ? NULL : &book->events[event - 1u];
    return found != NULL && found->removed == 0 && found->night == night;
}

supply_staff_pay supply_staff_pay_on(const supply_staff_book *book, int32_t night) {
    supply_staff_pay pay = {.missed = supply_staff_missed(book, night)};
    uint32_t count = book->row_count < SUPPLY_STAFF_ROWS ? book->row_count : SUPPLY_STAFF_ROWS;
    uint32_t events = book->event_count < SUPPLY_STAFF_EVENTS ? book->event_count : SUPPLY_STAFF_EVENTS;
    for (uint32_t index = 0; index < count; index++) {
        const supply_staff_row *row = &book->rows[index];
        if (row->dropped == 0 && on_night(book, row->event, night)) add_pay(&pay, row->pay_cents);
    }
    for (uint32_t index = 0; index < events; index++) {
        const supply_staff_event *event = &book->events[index];
        if (event->removed != 0 || event->night != night) continue;
        pay.events++;
        pay.missed = pay.missed || event->rows_missed != 0;
    }
    return pay;
}
