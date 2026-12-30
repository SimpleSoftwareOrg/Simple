#ifndef SYSTEMS_OUTSIDE_D1_D1_SEEN_D1_SEEN_H
#define SYSTEMS_OUTSIDE_D1_D1_SEEN_D1_SEEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    D1_SEEN_CAP = 768,
    D1_SEEN_BOOKINGS = 2048,
    D1_SEEN_BOOKING_PAGE = 25,
    D1_SEEN_CONTENTS = 512,
    D1_SEEN_CONTENT_PAGE = 5,
    D1_SEEN_FULL_EVERY_S = 21600,
    D1_SEEN_AGAIN_S = 3600,
    D1_SEEN_READERS = 1,
    D1_SEEN_GONE_PER_GAP = CALENDAR_GAP_REMOVES_MAX,
    D1_SEEN_COPIES_MAX = 8,
    D1_SEEN_FAMILIES = 5
};

enum { D1_SEEN_NONE, D1_SEEN_EVENT, D1_SEEN_SERIES, D1_SEEN_BOOKING, D1_SEEN_CONTENT };

enum { D1_SEEN_TEXTS, D1_SEEN_TICKETS, D1_SEEN_IMAGES, D1_SEEN_CONTENT_PARTS };

typedef struct d1_seen_row {
    uint8_t ident[D1_ID_BYTES];
    uint64_t digest;
    int64_t put_at_us;
    uint8_t family;
    uint8_t reserved[7];
} d1_seen_row;

typedef struct d1_seen_booking {
    uint8_t ident[D1_ID_BYTES];
    uint64_t digest;
    uint64_t held;
    int64_t cancelled_utc;
    int64_t put_at_us;
} d1_seen_booking;

typedef struct d1_seen_content {
    uint8_t ident[D1_ID_BYTES];
    uint64_t digest[D1_SEEN_CONTENT_PARTS];
} d1_seen_content;

typedef struct d1_seen_rows {
    int64_t full_at_us[D1_SEEN_FAMILIES];
    uint64_t page_go[D1_SEEN_FAMILIES];
    uint32_t count;
    uint8_t full[D1_SEEN_FAMILIES];
    uint8_t overflow;
    uint8_t readers;
    uint8_t page_opens[D1_SEEN_FAMILIES];
    uint8_t whole_table;
    uint8_t reserved[7];
    d1_seen_row rows[D1_SEEN_CAP];
    uint32_t booking_count;
    uint32_t reserved_count;
    d1_seen_booking bookings[D1_SEEN_BOOKINGS];
    uint32_t content_count;
    uint32_t reserved_contents;
    d1_seen_content contents[D1_SEEN_CONTENTS];
} d1_seen_rows;

typedef struct d1_seen_state {
    d1_seen_rows rows;
} d1_seen_state;

typedef struct d1_seen_span {
    uint8_t family;
    const uint8_t *after;
    const uint8_t *before;
} d1_seen_span;

typedef struct d1_seen_resv {
    const reservations_core *core;
    ev_bytes texts;
    int64_t cancelled_utc;
} d1_seen_resv;

typedef struct d1_seen_content_put {
    const uint8_t *ident;
    uint64_t digest;
    uint8_t part;
} d1_seen_content_put;

typedef struct d1_seen_view {
    const d1_seen_rows *rows;
    const outside_venue_venue *venue;
    int64_t now_us;
} d1_seen_view;

_Static_assert(sizeof(d1_seen_row) == 40, "a seen row is 40 bytes");
_Static_assert(sizeof(d1_seen_booking) == 48, "a seen reservation is 48 bytes");
_Static_assert(sizeof(d1_seen_content) == 40, "the seen content of an event is 40 bytes");
_Static_assert(sizeof(d1_seen_rows) == 120 + 40 * D1_SEEN_CAP + 48 * D1_SEEN_BOOKINGS + 40 * D1_SEEN_CONTENTS,
               "the selector d1.seen is 149,624 bytes");

extern const ev_module d1_seen_module;
extern const uint64_t d1_seen_start;

__attribute__((warn_unused_result)) uint64_t d1_seen_mix(uint64_t digest, const void *bytes, size_t count);
__attribute__((warn_unused_result)) uint8_t d1_seen_family_of(uint16_t operation);
__attribute__((warn_unused_result)) const d1_seen_row *d1_seen_find(const d1_seen_rows *seen, uint8_t family, const uint8_t ident[D1_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t d1_seen_inside(const d1_seen_rows *seen, const d1_seen_span *span);
__attribute__((warn_unused_result)) bool d1_seen_venue_has(const outside_venue_venue *venue, const d1_seen_row *row);
__attribute__((warn_unused_result)) uint32_t d1_seen_held_inside(const outside_venue_venue *venue, const d1_seen_span *span);
__attribute__((warn_unused_result)) bool d1_seen_same(const d1_seen_view *seen, const d1_seen_span *span, uint64_t digest);
__attribute__((warn_unused_result)) const d1_seen_booking *d1_seen_booking_find(const d1_seen_rows *seen, const uint8_t ident[D1_ID_BYTES]);
__attribute__((warn_unused_result)) bool d1_seen_booking_same(const d1_seen_view *seen, const d1_seen_resv *put);
__attribute__((warn_unused_result)) bool d1_seen_booking_streamed(const d1_seen_view *seen, const d1_seen_resv *put);
__attribute__((warn_unused_result)) bool d1_seen_content_same(const d1_seen_rows *seen, const d1_seen_content_put *put);
__attribute__((warn_unused_result)) bool d1_seen_lately(int64_t put_at_us, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t d1_seen_copies(const d1_seen_view *seen, const d1_seen_span *span);

#endif
