#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

_Static_assert(offsetof(reservations_core, name_bytes) == sizeof(outside_venue_core),
               "Outside's copy of a reservation is the put without its text lengths");

static uint32_t count_of(const d1_seen_rows *seen) {
    return seen->booking_count < D1_SEEN_BOOKINGS ? seen->booking_count : D1_SEEN_BOOKINGS;
}

static const uint32_t d1_seen_bookings_midpoint_divisor = 2u;

static uint32_t above(const d1_seen_rows *seen, const uint8_t *ident) {
    uint32_t low = 0;
    uint32_t high = count_of(seen);
    while (low < high) {
        uint32_t middle = low + (high - low) / d1_seen_bookings_midpoint_divisor;
        if (memcmp(ident, seen->bookings[middle].ident, D1_ID_BYTES) >= 0) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static d1_seen_booking *row_of(d1_seen_rows *seen, const uint8_t *ident) {
    uint32_t place = above(seen, ident);
    if (place == 0 || memcmp(seen->bookings[place - 1u].ident, ident, D1_ID_BYTES) != 0) return NULL;
    return &seen->bookings[place - 1u];
}

static d1_seen_booking *row_for(d1_seen_rows *seen, const uint8_t *ident) {
    uint32_t count = count_of(seen);
    uint32_t place = above(seen, ident);
    d1_seen_booking *row = row_of(seen, ident);
    if (row != NULL || count >= D1_SEEN_BOOKINGS) return row;
    row = &seen->bookings[place];
    memmove(row + 1, row, (count - place) * sizeof *row);
    memset(row, 0, sizeof *row);
    memcpy(row->ident, ident, D1_ID_BYTES);
    seen->booking_count = count + 1u;
    return row;
}

static void forget(d1_seen_rows *seen, const uint8_t *ident) {
    uint32_t place = above(seen, ident);
    uint32_t count = count_of(seen);
    if (row_of(seen, ident) == NULL) return;
    memmove(&seen->bookings[place - 1u], &seen->bookings[place], (count - place) * sizeof seen->bookings[0]);
    seen->booking_count = count - 1u;
    memset(&seen->bookings[count - 1u], 0, sizeof seen->bookings[0]);
}

static uint64_t digest_of(const reservations_core *core, ev_bytes texts) {
    return d1_seen_mix(d1_seen_mix(d1_seen_start, core, sizeof *core), texts.bytes, texts.len);
}

void d1_seen_rows_on_put_resv(d1_seen_rows *seen, const ev_head *head, const reservations_core *event, ev_bytes tail) {
    d1_seen_booking *row = row_for(seen, event->reservation);
    if (row == NULL) return;
    row->digest = digest_of(event, tail);
    row->cancelled_utc = 0;
    row->put_at_us = head->time_us;
}

void d1_seen_rows_on_put_cancelled(d1_seen_rows *seen, const ev_head *head, const reservations_cancelled *event) {
    d1_seen_booking *row = row_of(seen, event->reservation);
    (void)head;
    if (row != NULL) row->cancelled_utc = event->cancelled_utc;
}

void d1_seen_rows_on_resv_set(d1_seen_rows *seen, const ev_head *head, const reservations_core *event, ev_bytes tail) {
    d1_seen_booking *row = row_for(seen, event->reservation);
    (void)head;
    if (row != NULL) row->held = digest_of(event, tail);
}

void d1_seen_rows_on_resv_drop(d1_seen_rows *seen, const ev_head *head, const reservations_removal *event) {
    (void)head;
    forget(seen, event->reservation);
}

void d1_seen_rows_on_resv_removed(d1_seen_rows *seen, const ev_head *head, const reservations_removal *event) {
    (void)head;
    forget(seen, event->reservation);
}

const d1_seen_booking *d1_seen_booking_find(const d1_seen_rows *seen, const uint8_t ident[D1_ID_BYTES]) {
    uint32_t place;
    if (seen == NULL) return NULL;
    place = above(seen, ident);
    if (place == 0 || memcmp(seen->bookings[place - 1u].ident, ident, D1_ID_BYTES) != 0) return NULL;
    return &seen->bookings[place - 1u];
}

static bool held_as_put(const outside_venue_venue *venue, const reservations_core *core) {
    const outside_venue_record *record = outside_venue_record_of(venue, core->reservation);
    return record != NULL && memcmp(&record->core, core, sizeof record->core) == 0;
}

static const d1_seen_booking *put_before(const d1_seen_view *seen, const d1_seen_resv *put) {
    const d1_seen_booking *row = d1_seen_booking_find(seen->rows, put->core->reservation);
    if (row == NULL || seen->venue == NULL) return NULL;
    if (row->digest != digest_of(put->core, put->texts) || row->cancelled_utc != put->cancelled_utc) return NULL;
    return row;
}

static bool booking_held(const d1_seen_view *seen, const d1_seen_resv *put) {
    const d1_seen_booking *row = put_before(seen, put);
    return row != NULL && row->held == row->digest && held_as_put(seen->venue, put->core);
}

static bool full_owed(const d1_seen_rows *rows) {
    if (rows->whole_table != 0) return rows->full[D1_SEEN_BOOKING] != 0;
    return rows->full_at_us[D1_SEEN_BOOKING] == 0;
}

bool d1_seen_booking_streamed(const d1_seen_view *seen, const d1_seen_resv *put) {
    return seen->rows != NULL && !full_owed(seen->rows) && booking_held(seen, put);
}

bool d1_seen_booking_same(const d1_seen_view *seen, const d1_seen_resv *put) {
    const d1_seen_booking *row = put_before(seen, put);
    if (row == NULL || seen->rows->full[D1_SEEN_BOOKING] != 0) return false;
    return booking_held(seen, put) || d1_seen_lately(row->put_at_us, seen->now_us);
}
