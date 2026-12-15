#include <string.h>

#include "lib/fmt/eutime/eutime.h"

#include "systems/trade/supply/supply_staff/src/supply_staff_part.h"

_Static_assert(STAFF_ID_BYTES == SUPPLY_STAFF_ID_BYTES && CALENDAR_ID_BYTES == SUPPLY_STAFF_ID_BYTES, "one event id size");

void supply_staff_count(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

uint16_t supply_staff_find(const supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES]) {
    uint32_t count = book->event_count < SUPPLY_STAFF_EVENTS ? book->event_count : SUPPLY_STAFF_EVENTS;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(book->events[index].identity, identity, SUPPLY_STAFF_ID_BYTES) == 0) return index & UINT16_MAX;
    }
    return SUPPLY_STAFF_NOT_FOUND;
}

uint16_t supply_staff_claim(supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES]) {
    uint16_t found = supply_staff_find(book, identity);
    supply_staff_event *event;
    if (found != SUPPLY_STAFF_NOT_FOUND) return found;
    if (book->event_count >= SUPPLY_STAFF_EVENTS) {
        supply_staff_count(&book->unapplied);
        return SUPPLY_STAFF_NOT_FOUND;
    }
    event = &book->events[book->event_count];
    memset(event, 0, sizeof *event);
    memcpy(event->identity, identity, SUPPLY_STAFF_ID_BYTES);
    found = book->event_count & UINT16_MAX;
    book->event_count++;
    return found;
}

static supply_staff_event *newer_event(supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES],
                                       const ev_head *head) {
    uint16_t index = supply_staff_claim(book, identity);
    supply_staff_event *event;
    if (index == SUPPLY_STAFF_NOT_FOUND) return NULL;
    event = &book->events[index];
    if (head->time_us < event->time_us) return NULL;
    event->time_us = head->time_us;
    return event;
}

static void place_night(supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES], const ev_head *head,
                        int64_t start_utc) {
    supply_staff_event *event = newer_event(book, identity, head);
    if (event == NULL) return;
    event->night = eutime_night(start_utc, SUPPLY_STAFF_UTC_OFFSET_S);
    event->removed = 0;
}

void supply_staff_book_on_frozen(supply_staff_book *book, const ev_head *head, const staff_frozen *event) {
    place_night(book, event->event, head, event->start_utc);
}

void supply_staff_book_on_event_set(supply_staff_book *book, const ev_head *head, const calendar_event_set *event) {
    place_night(book, event->event_id, head, event->start_utc);
}

void supply_staff_book_on_event_removed(supply_staff_book *book, const ev_head *head, const calendar_drop_event *event) {
    supply_staff_event *found = newer_event(book, event->event_id, head);
    if (found != NULL) found->removed = 1;
}
