#include <stdbool.h>
#include <string.h>

#include "systems/venue/shared/venue_calendar_content/src/venue_calendar_content_glue.h"

void venue_calendar_content_note_unapplied(venue_calendar_content *state) {
    if (state->n_unapplied < UINT32_MAX) state->n_unapplied++;
}

uint32_t venue_calendar_content_find(const venue_calendar_content *state, const uint8_t event_id[16]) {
    uint32_t left;
    if (state == NULL || event_id == NULL) return VENUE_CALENDAR_CONTENT_MISSING;
    left = state->n_entries;
    for (uint32_t index = 0; index < VENUE_CALENDAR_CONTENT_ROWS && left > 0u; index++) {
        const venue_calendar_content_entry *entry = &state->entries[index];
        if (entry->used == 0u) continue;
        if (memcmp(entry->event_id, event_id, VENUE_CALENDAR_CONTENT_ID_BYTES) == 0) return index;
        left--;
    }
    return VENUE_CALENDAR_CONTENT_MISSING;
}

static venue_calendar_content_entry *claim_slot(venue_calendar_content *state, const uint8_t event_id[16]) {
    for (uint32_t index = 0; index < VENUE_CALENDAR_CONTENT_ROWS; index++) {
        venue_calendar_content_entry *entry = &state->entries[index];
        if (entry->used != 0u) continue;
        memset(entry, 0, sizeof *entry);
        memcpy(entry->event_id, event_id, VENUE_CALENDAR_CONTENT_ID_BYTES);
        entry->used = 1u;
        if (state->n_entries < UINT32_MAX) state->n_entries++;
        return entry;
    }
    return NULL;
}

venue_calendar_content_entry *venue_calendar_content_slot(venue_calendar_content *state, const uint8_t event_id[16]) {
    uint32_t index = venue_calendar_content_find(state, event_id);
    if (index != VENUE_CALENDAR_CONTENT_MISSING) return &state->entries[index];
    if (state->n_entries >= VENUE_CALENDAR_CONTENT_ROWS) return NULL;
    return claim_slot(state, event_id);
}

static bool part_bounds_valid(const calendar_event_content_set *event) {
    if (event->djs_bytes > CALENDAR_DJS_MAX || event->description_en_bytes > CALENDAR_DESCRIPTION_EN_MAX) return false;
    if (event->description_bg_bytes > CALENDAR_DESCRIPTION_BG_MAX) return false;
    if (event->short_description_en_bytes > CALENDAR_SHORT_DESCRIPTION_EN_MAX) return false;
    if (event->short_description_bg_bytes > CALENDAR_SHORT_DESCRIPTION_BG_MAX) return false;
    return event->dress_code_bytes <= CALENDAR_DRESS_CODE_MAX && event->dress_code_bg_bytes <= CALENDAR_DRESS_CODE_BG_MAX;
}

static bool lengths_valid(const calendar_event_content_set *event, ev_bytes tail, uint32_t *total_out) {
    uint32_t total = (uint32_t)event->djs_bytes + event->description_en_bytes + event->description_bg_bytes +
                     event->short_description_en_bytes + event->short_description_bg_bytes + event->dress_code_bytes +
                     event->dress_code_bg_bytes;
    *total_out = total;
    if (!part_bounds_valid(event) || event->cut_fields > CALENDAR_CONTENT_CUT_MASK) return false;
    return total == tail.len && (tail.bytes != NULL || total == 0u);
}

typedef struct content_cursor {
    const unsigned char *bytes;
    uint32_t pos;
} content_cursor;

static void copy_part(char *dest, size_t cap, content_cursor *cursor, uint16_t length) {
    memset(dest, 0, cap);
    if (length > 0u && cursor->bytes != NULL) memcpy(dest, cursor->bytes + cursor->pos, length);
    cursor->pos += length;
}

static void store_content_parts(venue_calendar_content_entry *entry, const calendar_event_content_set *event,
                                const unsigned char *bytes) {
    content_cursor cursor = {.bytes = bytes, .pos = 0u};
    copy_part(entry->djs, sizeof entry->djs, &cursor, event->djs_bytes);
    copy_part(entry->description_en, sizeof entry->description_en, &cursor, event->description_en_bytes);
    copy_part(entry->description_bg, sizeof entry->description_bg, &cursor, event->description_bg_bytes);
    copy_part(entry->short_description_en, sizeof entry->short_description_en, &cursor,
              event->short_description_en_bytes);
    copy_part(entry->short_description_bg, sizeof entry->short_description_bg, &cursor,
              event->short_description_bg_bytes);
    copy_part(entry->dress_code, sizeof entry->dress_code, &cursor, event->dress_code_bytes);
    copy_part(entry->dress_code_bg, sizeof entry->dress_code_bg, &cursor, event->dress_code_bg_bytes);
}

static void store_content_lengths(venue_calendar_content_entry *entry, const calendar_event_content_set *event) {
    entry->djs_bytes = event->djs_bytes;
    entry->description_en_bytes = event->description_en_bytes;
    entry->description_bg_bytes = event->description_bg_bytes;
    entry->short_description_en_bytes = event->short_description_en_bytes;
    entry->short_description_bg_bytes = event->short_description_bg_bytes;
    entry->dress_code_bytes = event->dress_code_bytes;
    entry->dress_code_bg_bytes = event->dress_code_bg_bytes;
    entry->cut_fields = event->cut_fields;
    entry->has_content = 1u;
}

void venue_calendar_content_all_on_content_set(venue_calendar_content *state, const ev_head *head,
                                           const calendar_event_content_set *event, ev_bytes tail) {
    uint32_t total = 0;
    venue_calendar_content_entry *entry;
    (void)head;
    if (!lengths_valid(event, tail, &total)) {
        venue_calendar_content_note_unapplied(state);
        return;
    }
    entry = venue_calendar_content_slot(state, event->event_id);
    if (entry == NULL) {
        venue_calendar_content_note_unapplied(state);
        return;
    }
    store_content_parts(entry, event, tail.bytes);
    store_content_lengths(entry, event);
}
