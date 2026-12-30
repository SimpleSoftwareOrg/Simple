#include <stdbool.h>
#include <string.h>

#include "systems/venue/shared/venue_calendar_content/src/venue_calendar_content_glue.h"

/* The head and at least one sign behind it: sizeof counts the closing NUL. */
enum { IMAGE_URL_LEAST = sizeof "https://" };

static bool ticket_rows_ok(const unsigned char *bytes, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        calendar_ticket_row row;
        memcpy(&row, bytes + (size_t)index * sizeof row, sizeof row);
        if (row.price < 0 || row.per_couple > 1u) return false;
        if (row.en_len > CALENDAR_TICKET_NAME_EN_MAX || row.bg_len > CALENDAR_TICKET_NAME_BG_MAX) return false;
    }
    return true;
}

static bool image_rows_ok(const unsigned char *bytes, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        calendar_image_row row;
        memcpy(&row, bytes + (size_t)index * sizeof row, sizeof row);
        if (row.var_len < 1u || row.var_len > CALENDAR_IMAGE_VARIANT_MAX) return false;
        if (row.url_len < IMAGE_URL_LEAST || row.url_len > CALENDAR_IMAGE_URL_MAX) return false;
    }
    return true;
}

void venue_calendar_content_all_on_tickets_set(venue_calendar_content *state, const ev_head *head,
                                           const calendar_event_tickets_set *event, ev_bytes tail) {
    uint32_t needed = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    venue_calendar_content_entry *entry;
    (void)head;
    if (event->count > CALENDAR_TICKETS_MAX || event->cut > 1u || tail.len != needed ||
        (tail.bytes == NULL && needed > 0u) || !ticket_rows_ok(tail.bytes, event->count)) {
        venue_calendar_content_note_unapplied(state);
        return;
    }
    entry = venue_calendar_content_slot(state, event->event_id);
    if (entry == NULL) {
        venue_calendar_content_note_unapplied(state);
        return;
    }
    memset(entry->tickets, 0, sizeof entry->tickets);
    if (needed > 0u) memcpy(entry->tickets, tail.bytes, needed);
    entry->tickets_count = event->count;
    entry->tickets_cut = event->cut;
    entry->has_tickets = 1u;
}

void venue_calendar_content_all_on_images_set(venue_calendar_content *state, const ev_head *head,
                                          const calendar_event_images_set *event, ev_bytes tail) {
    uint32_t needed = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    venue_calendar_content_entry *entry;
    (void)head;
    if (event->count > CALENDAR_IMAGES_MAX || event->cut > 1u || tail.len != needed ||
        (tail.bytes == NULL && needed > 0u) || !image_rows_ok(tail.bytes, event->count)) {
        venue_calendar_content_note_unapplied(state);
        return;
    }
    entry = venue_calendar_content_slot(state, event->event_id);
    if (entry == NULL) {
        venue_calendar_content_note_unapplied(state);
        return;
    }
    memset(entry->images, 0, sizeof entry->images);
    if (needed > 0u) memcpy(entry->images, tail.bytes, needed);
    entry->images_count = event->count;
    entry->images_cut = event->cut;
    entry->has_images = 1u;
}

void venue_calendar_content_all_on_event_removed(venue_calendar_content *state, const ev_head *head,
                                             const calendar_drop_event *event) {
    uint32_t index = venue_calendar_content_find(state, event->event_id);
    (void)head;
    if (index == VENUE_CALENDAR_CONTENT_MISSING) return;
    memset(&state->entries[index], 0, sizeof state->entries[index]);
    if (state->n_entries > 0u) state->n_entries--;
}
