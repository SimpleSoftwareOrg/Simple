#include <limits.h>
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

static uint32_t missed_place(int32_t night) {
    int64_t days = (int64_t)night - SUPPLY_STAFF_MISSED_FROM;
    if (days < 0 || days >= (int64_t)SUPPLY_STAFF_MISSED_BYTES * CHAR_BIT) return UINT32_MAX;
    return days & UINT32_MAX;
}

static void miss_night(supply_staff_book *book, int32_t night) {
    uint32_t place = missed_place(night);
    if (place != UINT32_MAX) book->missed[place / CHAR_BIT] |= (1u << place % CHAR_BIT) & UINT8_MAX;
}

bool supply_staff_missed(const supply_staff_book *book, int32_t night) {
    uint32_t place = missed_place(night);
    return place != UINT32_MAX && (book->missed[place / CHAR_BIT] >> place % CHAR_BIT & 1u) != 0;
}

static void place_night(supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES], const ev_head *head,
                        int64_t start_utc) {
    supply_staff_event *event = newer_event(book, identity, head);
    int32_t night = eutime_night(start_utc, SUPPLY_STAFF_UTC_OFFSET_S);
    if (event == NULL && supply_staff_find(book, identity) == SUPPLY_STAFF_NOT_FOUND) miss_night(book, night);
    if (event == NULL) return;
    event->night = night;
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
