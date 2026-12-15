#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static const uint8_t *venue_ident(const outside_venue_venue *venue, uint8_t family, uint32_t slot) {
    if (family == D1_SEEN_EVENT && slot < OUTSIDE_VENUE_EVENTS_CAP && venue->calendar.events[slot].used != 0) {
        return venue->calendar.events[slot].core.event_id;
    }
    if (family == D1_SEEN_SERIES && slot < OUTSIDE_VENUE_SERIES_CAP) return venue->calendar.series[slot].series_id;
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

static uint16_t text_bytes(const char *text) {
    uint16_t length = 0;
    while (length < OUTSIDE_VENUE_TEXT && text[length] != 0) length++;
    return length;
}

static uint64_t event_text(uint64_t digest, const uint8_t *ident, const char *text) {
    calendar_put_name put;
    memset(&put, 0, sizeof put);
    memcpy(put.event_id, ident, D1_ID_BYTES);
    put.text_bytes = text_bytes(text);
    return d1_seen_mix(d1_seen_mix(digest, &put, sizeof put), text, put.text_bytes);
}

static uint64_t event_digest(const outside_venue_event *event) {
    calendar_put_event_series series;
    uint64_t digest = d1_seen_mix(d1_seen_start, &event->core, sizeof event->core);
    digest = event_text(digest, event->core.event_id, event->name);
    digest = event_text(digest, event->core.event_id, event->slug);
    memcpy(series.event_id, event->core.event_id, D1_ID_BYTES);
    memcpy(series.series_id, event->series, D1_ID_BYTES);
    return d1_seen_mix(digest, &series, sizeof series);
}

static uint64_t series_digest(const outside_venue_series *series) {
    calendar_put_series put;
    memset(&put, 0, sizeof put);
    memcpy(put.series_id, series->series_id, D1_ID_BYTES);
    put.name_bytes = text_bytes(series->name);
    return d1_seen_mix(d1_seen_mix(d1_seen_start, &put, sizeof put), series->name, put.name_bytes);
}

bool d1_seen_venue_has(const outside_venue_venue *venue, const d1_seen_row *row) {
    if (venue == NULL || row == NULL || zero_ident(row->ident)) return false;
    for (uint32_t slot = 0; slot < OUTSIDE_VENUE_EVENTS_CAP; slot++) {
        const uint8_t *held = venue_ident(venue, row->family, slot);
        if (held == NULL || memcmp(held, row->ident, D1_ID_BYTES) != 0) continue;
        if (row->family == D1_SEEN_SERIES) return series_digest(&venue->calendar.series[slot]) == row->digest;
        return event_digest(&venue->calendar.events[slot]) == row->digest;
    }
    return false;
}

uint32_t d1_seen_held_inside(const outside_venue_venue *venue, const d1_seen_span *span) {
    uint32_t count = 0;
    if (venue == NULL) return 0;
    for (uint32_t slot = 0; slot < OUTSIDE_VENUE_EVENTS_CAP; slot++) {
        const uint8_t *held = venue_ident(venue, span->family, slot);
        if (held != NULL && !zero_ident(held) && inside(span, held)) count++;
    }
    return count;
}
