#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

_Static_assert((int)VENUE_CALENDAR_CONTENT_ROWS == (int)VENUE_CALENDAR_EVENTS_CAP, "every event of the calendar has room for its content");

static bool content_room_ok(const venue_calendar_content *content, const uint8_t event_id[16]) {
    if (venue_calendar_content_of(content, event_id) != NULL) return true;
    return content->n_entries < VENUE_CALENDAR_CONTENT_ROWS;
}

static bool djs_valid(const unsigned char *bytes, uint16_t length) {
    size_t start = 0;
    uint32_t count = 0;
    if (length == 0u) return true;
    if (!cal_utf8_no_nul(bytes, length)) return false;
    for (size_t pos = 0; pos <= length; pos++) {
        if (pos < length && bytes[pos] != '\n') continue;
        size_t part = pos - start;
        count++;
        if (part == 0u || part > CALENDAR_DJ_NAME_MAX || count > CALENDAR_DJS_COUNT_MAX) return false;
        start = pos + 1u;
    }
    return true;
}

static bool part_bounds_ok(const calendar_put_content *event) {
    if (event->djs_bytes > CALENDAR_DJS_MAX || event->description_en_bytes > CALENDAR_DESCRIPTION_EN_MAX) return false;
    if (event->description_bg_bytes > CALENDAR_DESCRIPTION_BG_MAX) return false;
    if (event->short_description_en_bytes > CALENDAR_SHORT_DESCRIPTION_EN_MAX) return false;
    if (event->short_description_bg_bytes > CALENDAR_SHORT_DESCRIPTION_BG_MAX) return false;
    return event->dress_code_bytes <= CALENDAR_DRESS_CODE_MAX && event->dress_code_bg_bytes <= CALENDAR_DRESS_CODE_BG_MAX;
}

static bool content_lengths_ok(const calendar_put_content *event, uint32_t tail_bytes) {
    uint32_t total = (uint32_t)event->djs_bytes + event->description_en_bytes + event->description_bg_bytes +
                     event->short_description_en_bytes + event->short_description_bg_bytes + event->dress_code_bytes +
                     event->dress_code_bg_bytes;
    if (!cal_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->cut_fields > CALENDAR_CONTENT_CUT_MASK || !part_bounds_ok(event)) return false;
    return total == tail_bytes;
}

static bool content_tail_ok(const calendar_put_content *event, const unsigned char *tail) {
    uint32_t pos = event->djs_bytes;
    const uint16_t lengths[] = {event->description_en_bytes, event->description_bg_bytes,
                                 event->short_description_en_bytes, event->short_description_bg_bytes,
                                 event->dress_code_bytes, event->dress_code_bg_bytes};
    if (!djs_valid(tail, event->djs_bytes)) return false;
    for (size_t idx = 0; idx < sizeof lengths / sizeof lengths[0]; idx++) {
        if (lengths[idx] == 0u) continue;
        if (tail == NULL || !cal_utf8_no_nul(tail + pos, lengths[idx])) return false;
        pos += lengths[idx];
    }
    return true;
}

static bool same_slice(const char *stored, uint16_t stored_len, const unsigned char *incoming, uint16_t length) {
    if (stored_len != length) return false;
    return length == 0u || (incoming != NULL && memcmp(stored, incoming, length) == 0);
}

static bool text_parts_same(const venue_calendar_content_entry *entry, const calendar_put_content *event,
                            const unsigned char *tail) {
    const uint16_t have[] = {entry->djs_bytes, entry->description_en_bytes, entry->description_bg_bytes,
                              entry->short_description_en_bytes, entry->short_description_bg_bytes,
                              entry->dress_code_bytes, entry->dress_code_bg_bytes};
    const uint16_t want[] = {event->djs_bytes, event->description_en_bytes, event->description_bg_bytes,
                              event->short_description_en_bytes, event->short_description_bg_bytes,
                              event->dress_code_bytes, event->dress_code_bg_bytes};
    const char *const ptrs[] = {entry->djs, entry->description_en, entry->description_bg,
                                 entry->short_description_en, entry->short_description_bg,
                                 entry->dress_code, entry->dress_code_bg};
    uint32_t pos = 0;
    for (size_t idx = 0; idx < sizeof want / sizeof want[0]; idx++) {
        const unsigned char *incoming = want[idx] == 0u || tail == NULL ? NULL : tail + pos;
        if (!same_slice(ptrs[idx], have[idx], incoming, want[idx])) return false;
        pos += want[idx];
    }
    return true;
}

static bool content_unchanged(const venue_calendar_content_entry *entry, const calendar_put_content *event,
                              const unsigned char *tail) {
    if (entry == NULL || entry->has_content == 0u || entry->cut_fields != event->cut_fields) return false;
    return text_parts_same(entry, event, tail);
}

static void emit_content_fact(ev_out *out, const calendar_put_content *event, const unsigned char *tail,
                              uint32_t tail_bytes) {
    calendar_event_content_set fact;
    unsigned char *dest;
    memcpy(&fact, event, sizeof fact);
    dest = cal_emit_calendar_event_content_set(out, &fact, tail_bytes);
    if (dest == NULL) return;
    if (tail_bytes > 0u) memcpy(dest, tail, tail_bytes);
    ev_commit(out);
}

void cal_on_put_content(const ev_view *view, const ev_head *head, const calendar_put_content *event, ev_out *out) {
    const venue_calendar_content *content = cal_read_content(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    (void)head;
    if (content == NULL) return;
    if (!content_lengths_ok(event, tail_bytes) || (tail_bytes > 0u && tail == NULL) || !content_tail_ok(event, tail)) {
        (void)cal_reject(out, event->event_id, CALENDAR_REJECTED_BAD_TEXT);
        return;
    }
    if (!content_room_ok(content, event->event_id)) {
        (void)cal_reject(out, event->event_id, CALENDAR_REJECTED_FULL);
        return;
    }
    if (content_unchanged(venue_calendar_content_of(content, event->event_id), event, tail)) return;
    emit_content_fact(out, event, tail, tail_bytes);
}
