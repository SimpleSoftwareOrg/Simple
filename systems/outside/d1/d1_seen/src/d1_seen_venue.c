#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static const uint8_t *venue_ident(const outside_venue_venue *venue, uint8_t family, uint32_t slot) {
    if (family == D1_SEEN_EVENT && slot < OUTSIDE_VENUE_EVENTS_CAP && venue->calendar.events[slot].used != 0) {
        return venue->calendar.events[slot].core.event_id;
    }
    if (family == D1_SEEN_SERIES && slot < OUTSIDE_VENUE_SERIES_CAP) return venue->calendar.series[slot].series_id;
    if (family == D1_SEEN_RESV && slot < OUTSIDE_VENUE_RECORDS_CAP &&
        (venue->reservations.records[slot].flags & OUTSIDE_VENUE_RECORD_USED) != 0) {
        return venue->reservations.records[slot].core.reservation;
    }
    return NULL;
}

static bool zero_ident(const uint8_t *ident) {
    for (uint32_t index = 0; index < D1_ID_BYTES; index++) {
        if (ident[index] != 0) return false;
    }
    return true;
}

static bool inside(const d1_seen_span *span, const uint8_t *ident) {
    bool above = span->after == NULL || memcmp(span->after, ident, D1_ID_BYTES) < 0;
    return above && (span->before == NULL || memcmp(ident, span->before, D1_ID_BYTES) < 0);
}

bool d1_seen_held(const outside_venue_venue *venue, uint8_t family, const uint8_t ident[D1_ID_BYTES]) {
    if (venue == NULL || ident == NULL || zero_ident(ident)) return false;
    for (uint32_t slot = 0; slot < OUTSIDE_VENUE_RECORDS_CAP; slot++) {
        const uint8_t *held = venue_ident(venue, family, slot);
        if (held != NULL && memcmp(held, ident, D1_ID_BYTES) == 0) return true;
    }
    return false;
}

uint32_t d1_seen_held_inside(const outside_venue_venue *venue, const d1_seen_span *span) {
    uint32_t count = 0;
    if (venue == NULL || span->family == D1_SEEN_RESV) return 0;
    for (uint32_t slot = 0; slot < OUTSIDE_VENUE_EVENTS_CAP; slot++) {
        const uint8_t *held = venue_ident(venue, span->family, slot);
        if (held != NULL && !zero_ident(held) && inside(span, held)) count++;
    }
    return count;
}
