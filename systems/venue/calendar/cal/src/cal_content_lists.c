#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/venue/calendar/cal/src/cal_glue.h"

static bool content_lists_room_ok(const venue_calendar_content *content, const uint8_t event_id[16]) {
    if (venue_calendar_content_of(content, event_id) != NULL) return true;
    return content->n_entries < VENUE_CALENDAR_CONTENT_ROWS;
}

static bool ticket_row_valid(const calendar_ticket_row *row) {
    if (row->price < 0 || row->per_couple > 1u) return false;
    if (row->en_len > CALENDAR_TICKET_NAME_EN_MAX || row->bg_len > CALENDAR_TICKET_NAME_BG_MAX) return false;
    if (!cal_all_zero(row->reserved, sizeof row->reserved)) return false;
    if (!cal_all_zero(row->name_en + row->en_len, sizeof row->name_en - row->en_len)) return false;
    if (!cal_all_zero(row->name_bg + row->bg_len, sizeof row->name_bg - row->bg_len)) return false;
    if (!cal_utf8_no_nul((const unsigned char *)row->name_en, row->en_len)) return false;
    return cal_utf8_no_nul((const unsigned char *)row->name_bg, row->bg_len);
}

static bool tickets_valid(const calendar_put_tickets *event, const unsigned char *tail, uint32_t tail_bytes) {
    uint32_t needed = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    if (!cal_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->count > CALENDAR_TICKETS_MAX || event->cut > 1u) return false;
    if (tail_bytes != needed || (needed > 0u && tail == NULL)) return false;
    for (uint8_t idx = 0; idx < event->count; idx++) {
        calendar_ticket_row row;
        memcpy(&row, tail + (size_t)idx * sizeof row, sizeof row);
        if (!ticket_row_valid(&row)) return false;
    }
    return true;
}

static bool variant_valid(const char *variant, uint8_t length) {
    if (length < 1u || length > CALENDAR_IMAGE_VARIANT_MAX) return false;
    for (uint8_t idx = 0; idx < length; idx++) {
        unsigned char letter = (unsigned char)variant[idx];
        bool allowed = (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '-';
        if (!allowed) return false;
    }
    return true;
}

static bool url_valid(const char *url, uint16_t length) {
    static const char prefix[] = "https://";
    if (length < sizeof prefix || length > CALENDAR_IMAGE_URL_MAX) return false;
    if (memcmp(url, prefix, sizeof prefix - 1u) != 0) return false;
    for (uint16_t idx = 0; idx < length; idx++) {
        if (!core_ascii_visible((unsigned char)url[idx])) return false;
    }
    return true;
}

static bool image_row_valid(const calendar_image_row *row) {
    if (row->reserved != 0u || !cal_all_zero(row->pad, sizeof row->pad)) return false;
    if (!variant_valid(row->variant, row->var_len) || !url_valid(row->url, row->url_len)) return false;
    if (!cal_all_zero(row->variant + row->var_len, sizeof row->variant - row->var_len)) return false;
    return cal_all_zero(row->url + row->url_len, sizeof row->url - row->url_len);
}

static bool images_valid(const calendar_put_images *event, const unsigned char *tail, uint32_t tail_bytes) {
    uint32_t needed = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    if (!cal_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->count > CALENDAR_IMAGES_MAX || event->cut > 1u) return false;
    if (tail_bytes != needed || (needed > 0u && tail == NULL)) return false;
    for (uint8_t idx = 0; idx < event->count; idx++) {
        calendar_image_row row;
        memcpy(&row, tail + (size_t)idx * sizeof row, sizeof row);
        if (!image_row_valid(&row)) return false;
    }
    return true;
}

static bool tickets_unchanged(const venue_calendar_content_entry *entry, const calendar_put_tickets *event,
                              const unsigned char *tail, uint32_t tail_bytes) {
    if (entry == NULL || entry->has_tickets == 0u) return false;
    if (entry->tickets_count != event->count || entry->tickets_cut != event->cut) return false;
    return tail_bytes == 0u || memcmp(entry->tickets, tail, tail_bytes) == 0;
}

static bool images_unchanged(const venue_calendar_content_entry *entry, const calendar_put_images *event,
                             const unsigned char *tail, uint32_t tail_bytes) {
    if (entry == NULL || entry->has_images == 0u) return false;
    if (entry->images_count != event->count || entry->images_cut != event->cut) return false;
    return tail_bytes == 0u || memcmp(entry->images, tail, tail_bytes) == 0;
}

static void emit_tickets_fact(ev_out *out, const calendar_put_tickets *event, const unsigned char *tail,
                              uint32_t tail_bytes) {
    calendar_event_tickets_set fact;
    unsigned char *dest;
    memcpy(&fact, event, sizeof fact);
    dest = cal_emit_calendar_event_tickets_set(out, &fact, tail_bytes);
    if (dest == NULL) return;
    if (tail_bytes > 0u) memcpy(dest, tail, tail_bytes);
    ev_commit(out);
}

static void emit_images_fact(ev_out *out, const calendar_put_images *event, const unsigned char *tail,
                             uint32_t tail_bytes) {
    calendar_event_images_set fact;
    unsigned char *dest;
    memcpy(&fact, event, sizeof fact);
    dest = cal_emit_calendar_event_images_set(out, &fact, tail_bytes);
    if (dest == NULL) return;
    if (tail_bytes > 0u) memcpy(dest, tail, tail_bytes);
    ev_commit(out);
}

void cal_on_put_tickets(const ev_view *view, const ev_head *head, const calendar_put_tickets *event, ev_out *out) {
    const venue_calendar_content *content = cal_read_content(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    (void)head;
    if (content == NULL) return;
    if (!tickets_valid(event, tail, tail_bytes)) {
        (void)cal_reject(out, event->event_id, CALENDAR_REJECTED_BAD_TEXT);
        return;
    }
    if (!content_lists_room_ok(content, event->event_id)) {
        (void)cal_reject(out, event->event_id, CALENDAR_REJECTED_FULL);
        return;
    }
    if (tickets_unchanged(venue_calendar_content_of(content, event->event_id), event, tail, tail_bytes)) return;
    emit_tickets_fact(out, event, tail, tail_bytes);
}

void cal_on_put_images(const ev_view *view, const ev_head *head, const calendar_put_images *event, ev_out *out) {
    const venue_calendar_content *content = cal_read_content(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    (void)head;
    if (content == NULL) return;
    if (!images_valid(event, tail, tail_bytes)) {
        (void)cal_reject(out, event->event_id, CALENDAR_REJECTED_BAD_TEXT);
        return;
    }
    if (!content_lists_room_ok(content, event->event_id)) {
        (void)cal_reject(out, event->event_id, CALENDAR_REJECTED_FULL);
        return;
    }
    if (images_unchanged(venue_calendar_content_of(content, event->event_id), event, tail, tail_bytes)) return;
    emit_images_fact(out, event, tail, tail_bytes);
}
