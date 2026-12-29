#include <string.h>

#include "systems/pictures/shared/nights/src/nights_internal.h"

bool nights_filled(const uint8_t *bytes, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) {
        if (bytes[index] != 0) return true;
    }
    return false;
}

void nights_count(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1;
}

static bool calendar_core_valid(const calendar_event_set *event) {
    if (!nights_filled(event->event_id, NIGHTS_ID_BYTES) || event->end_utc <= event->start_utc) return false;
    return !nights_filled(event->reserved, sizeof event->reserved);
}

void nights_book_on_event_set(nights_book *book, const ev_head *head, const calendar_event_set *event) {
    if (!calendar_core_valid(event)) {
        nights_count(&book->unapplied);
        return;
    }
    nights_see(book, head->time_us);
    nights_arrival arrival = {.event_id = event->event_id, .end_s = event->end_utc, .part = NIGHTS_HAS_CORE};
    nights_night *night = nights_claim(book, &arrival);
    if (night == NULL) return;
    night->start_s = event->start_utc;
    night->end_s = event->end_utc;
    night->brand = event->brand;
    night->extra_brands = event->extra_brands;
    night->status = event->status;
    nights_hash(book, night);
}

void nights_book_on_named(nights_book *book, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    if (!nights_filled(event->event_id, NIGHTS_ID_BYTES) || event->text_bytes != tail.len ||
        nights_filled(event->reserved, sizeof event->reserved)) {
        nights_count(&book->unapplied);
        return;
    }
    nights_see(book, head->time_us);
    nights_night *night = nights_part(book, event->event_id, NIGHTS_HAS_NAME);
    if (night == NULL) return;
    memset(night->name, 0, sizeof night->name);
    night->name_bytes = 0;
    if (event->text_bytes > NIGHTS_NAME) {
        nights_count(&book->unapplied);
    } else if (event->text_bytes > 0) {
        memcpy(night->name, tail.bytes, event->text_bytes);
        night->name_bytes = event->text_bytes & UINT8_MAX;
    }
    nights_hash(book, night);
}

void nights_book_on_removed(nights_book *book, const ev_head *head, const calendar_drop_event *event) {
    if (!nights_filled(event->event_id, NIGHTS_ID_BYTES)) {
        nights_count(&book->unapplied);
        return;
    }
    nights_see(book, head->time_us);
    nights_lost_forget(book, event->event_id);
    nights_night *night = nights_held(book, event->event_id);
    if (night != NULL) memset(night, 0, sizeof *night);
}

void nights_book_on_series(nights_book *book, const ev_head *head, const calendar_put_event_series *event) {
    if (!nights_filled(event->event_id, NIGHTS_ID_BYTES)) {
        nights_count(&book->unapplied);
        return;
    }
    nights_see(book, head->time_us);
    nights_night *night = nights_part(book, event->event_id, NIGHTS_HAS_SERIES);
    if (night == NULL) return;
    memcpy(night->series_id, event->series_id, NIGHTS_ID_BYTES);
}
