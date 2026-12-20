#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/shared/venue_calendar_content/src/venue_calendar_content_glue.h"

const venue_calendar_content_entry *venue_calendar_content_of(const venue_calendar_content *state,
                                                              const uint8_t event_id[16]) {
    uint32_t index = venue_calendar_content_find(state, event_id);
    if (index == VENUE_CALENDAR_CONTENT_MISSING) return NULL;
    return &state->entries[index];
}

static size_t split_djs(const char *bytes, uint16_t length, core_str_t *out, size_t cap) {
    size_t written = 0;
    size_t start = 0;
    for (size_t pos = 0; pos <= length && written < cap; pos++) {
        if (pos < length && bytes[pos] != '\n') continue;
        if (pos > start) {
            out[written] = (core_str_t){bytes + start, pos - start};
            written++;
        }
        start = pos + 1u;
    }
    return written;
}

size_t venue_calendar_content_djs(const venue_calendar_content *state, const uint8_t event_id[16], core_str_t *out,
                                  size_t cap) {
    const venue_calendar_content_entry *entry = venue_calendar_content_of(state, event_id);
    if (entry == NULL || entry->has_content == 0u || out == NULL || cap == 0u) return 0;
    if (entry->djs_bytes == 0u || entry->djs_bytes > CALENDAR_DJS_MAX) return 0;
    return split_djs(entry->djs, entry->djs_bytes, out, cap);
}

size_t venue_calendar_content_tickets(const venue_calendar_content *state, const uint8_t event_id[16],
                                      calendar_ticket_row *out, size_t cap) {
    const venue_calendar_content_entry *entry = venue_calendar_content_of(state, event_id);
    size_t count;
    if (entry == NULL || entry->has_tickets == 0u || out == NULL || cap == 0u) return 0;
    count = entry->tickets_count <= CALENDAR_TICKETS_MAX ? entry->tickets_count : CALENDAR_TICKETS_MAX;
    if (count > cap) count = cap;
    if (count > 0u) memcpy(out, entry->tickets, count * sizeof(calendar_ticket_row));
    return count;
}

static void sort_image_order(const calendar_image_row *images, uint8_t *order, uint8_t count) {
    for (uint8_t idx = 0; idx < count; idx++) order[idx] = idx;
    for (uint8_t idx = 1; idx < count; idx++) {
        uint8_t picked = order[idx];
        uint8_t pos = idx;
        while (pos > 0u && images[order[pos - 1u]].order > images[picked].order) {
            order[pos] = order[pos - 1u];
            pos--;
        }
        order[pos] = picked;
    }
}

size_t venue_calendar_content_images(const venue_calendar_content *state, const uint8_t event_id[16],
                                     calendar_image_row *out, size_t cap) {
    const venue_calendar_content_entry *entry = venue_calendar_content_of(state, event_id);
    uint8_t order[CALENDAR_IMAGES_MAX];
    uint8_t count;
    size_t written;
    if (entry == NULL || entry->has_images == 0u || out == NULL || cap == 0u) return 0;
    count = entry->images_count <= CALENDAR_IMAGES_MAX ? entry->images_count : CALENDAR_IMAGES_MAX;
    sort_image_order(entry->images, order, count);
    written = count < cap ? count : cap;
    for (size_t idx = 0; idx < written; idx++) out[idx] = entry->images[order[idx]];
    return written;
}

static bool row_matches_variant(const calendar_image_row *row, const char *variant, size_t wanted_len) {
    return row->var_len == wanted_len && memcmp(row->variant, variant, wanted_len) == 0;
}

static bool variant_ready(const venue_calendar_content_entry *entry, size_t wanted_len) {
    if (entry == NULL || entry->has_images == 0u) return false;
    return wanted_len > 0u && wanted_len <= CALENDAR_IMAGE_VARIANT_MAX;
}

const calendar_image_row *venue_calendar_content_image_by_variant(const venue_calendar_content *state,
                                                                  const uint8_t event_id[16], const char *variant) {
    const venue_calendar_content_entry *entry = venue_calendar_content_of(state, event_id);
    size_t wanted_len = variant == NULL ? 0u : strlen(variant);
    uint8_t count;
    const calendar_image_row *best = NULL;
    if (!variant_ready(entry, wanted_len)) return NULL;
    count = entry->images_count <= CALENDAR_IMAGES_MAX ? entry->images_count : CALENDAR_IMAGES_MAX;
    for (uint8_t idx = 0; idx < count; idx++) {
        const calendar_image_row *row = &entry->images[idx];
        if (!row_matches_variant(row, variant, wanted_len)) continue;
        if (best == NULL || row->order < best->order) best = row;
    }
    return best;
}

uint16_t venue_calendar_content_cut(const venue_calendar_content *state, const uint8_t event_id[16]) {
    const venue_calendar_content_entry *entry = venue_calendar_content_of(state, event_id);
    uint16_t mask = 0;
    if (entry == NULL) return 0;
    if (entry->has_content != 0u) mask = entry->cut_fields & CALENDAR_CONTENT_CUT_MASK;
    if (entry->has_tickets != 0u && entry->tickets_cut != 0u) mask |= VENUE_CALENDAR_CUT_TICKETS;
    if (entry->has_images != 0u && entry->images_cut != 0u) mask |= VENUE_CALENDAR_CUT_IMAGES;
    return mask;
}
