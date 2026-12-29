#include <string.h>

#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"
#include "tools/dump/new/dump_new.h"

static bool after_id(const uint8_t *candidate, const uint8_t *previous, const uint8_t *best) {
    if (previous != NULL && memcmp(candidate, previous, VENUE_CALENDAR_CONTENT_ID_BYTES) <= 0) return false;
    return best == NULL || memcmp(candidate, best, VENUE_CALENDAR_CONTENT_ID_BYTES) < 0;
}

static const venue_calendar_content_entry *next_entry(const venue_calendar_content *content, const uint8_t *previous) {
    const venue_calendar_content_entry *best = NULL;
    for (size_t index = 0; index < VENUE_CALENDAR_CONTENT_ROWS; index++) {
        const venue_calendar_content_entry *entry = &content->entries[index];
        if (entry->used == 0) continue;
        if (after_id(entry->event_id, previous, best == NULL ? NULL : best->event_id)) best = entry;
    }
    return best;
}

static void print_entry_lengths(dump_new_writer *writer, const venue_calendar_content_entry *entry) {
    dump_new_unsigned(writer, "djs_bytes", entry->djs_bytes);
    dump_new_unsigned(writer, "description_en_bytes", entry->description_en_bytes);
    dump_new_unsigned(writer, "description_bg_bytes", entry->description_bg_bytes);
    dump_new_unsigned(writer, "short_description_en_bytes", entry->short_description_en_bytes);
    dump_new_unsigned(writer, "short_description_bg_bytes", entry->short_description_bg_bytes);
    dump_new_unsigned(writer, "dress_code_bytes", entry->dress_code_bytes);
    dump_new_unsigned(writer, "dress_code_bg_bytes", entry->dress_code_bg_bytes);
}

static void print_entry(dump_new_writer *writer, const venue_calendar_content_entry *entry) {
    dump_new_begin(writer, "calendar_content.entry");
    dump_new_hex(writer, "id", entry->event_id, VENUE_CALENDAR_CONTENT_ID_BYTES);
    dump_new_unsigned(writer, "has_content", entry->has_content);
    dump_new_unsigned(writer, "has_tickets", entry->has_tickets);
    dump_new_unsigned(writer, "has_images", entry->has_images);
    dump_new_unsigned(writer, "cut_fields", entry->cut_fields);
    print_entry_lengths(writer, entry);
    dump_new_unsigned(writer, "tickets", entry->tickets_count);
    dump_new_unsigned(writer, "tickets_cut", entry->tickets_cut);
    dump_new_unsigned(writer, "images", entry->images_count);
    dump_new_unsigned(writer, "images_cut", entry->images_cut);
    dump_new_end(writer);
}

void dump_new_calendar_content(dump_new_writer *writer) {
    const venue_calendar_content *content = dump_new_state_of(writer, "venue.calendar_content", sizeof(venue_calendar_content));
    const venue_calendar_content_entry *entry;
    if (content == NULL) return;
    entry = next_entry(content, NULL);
    while (entry != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_entry(writer, entry);
        entry = next_entry(content, entry->event_id);
    }
    dump_new_begin(writer, "calendar_content.counts");
    dump_new_unsigned(writer, "entries", content->n_entries);
    dump_new_unsigned(writer, "unapplied", content->n_unapplied);
    dump_new_end(writer);
}
