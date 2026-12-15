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

static void place_night(supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES], int64_t start_utc) {
    uint16_t index = supply_staff_claim(book, identity);
    if (index == SUPPLY_STAFF_NOT_FOUND) return;
    book->events[index].night = eutime_night(start_utc, SUPPLY_STAFF_UTC_OFFSET_S);
    book->events[index].removed = 0;
}

void supply_staff_book_on_frozen(supply_staff_book *book, const ev_head *head, const staff_frozen *event) {
    (void)head;
    place_night(book, event->event, event->start_utc);
}

void supply_staff_book_on_event_set(supply_staff_book *book, const ev_head *head, const calendar_event_set *event) {
    (void)head;
    place_night(book, event->event_id, event->start_utc);
}

void supply_staff_book_on_event_removed(supply_staff_book *book, const ev_head *head, const calendar_drop_event *event) {
    uint16_t index = supply_staff_find(book, event->event_id);
    (void)head;
    if (index != SUPPLY_STAFF_NOT_FOUND) book->events[index].removed = 1;
}
