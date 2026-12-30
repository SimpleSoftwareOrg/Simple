#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/editorial/draft_text/draft_event_checks.h"
#include "systems/posting/editorial/draft_text/draft_text.h"

bool drafting_valid_core(const calendar_event_set *event) {
    if (event->brand < 1u || event->brand > CALENDAR_BRANDS_MAX || event->status > CALENDAR_STATUS_MAX) return false;
    if (event->kind > CALENDAR_KIND_MAX || event->flags > CALENDAR_FLAGS_MAX) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved) && event->end_utc >= event->start_utc;
}

bool drafting_valid_short_text(const calendar_put_name *event, ev_bytes tail) {
    if (event->text_bytes > CALENDAR_TEXT_MAX || !drafting_valid_tail(event->text_bytes, tail)) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}

bool drafting_valid_content(const calendar_event_content_set *event, ev_bytes tail, drafting_content_parts *parts) {
    if (event->cut_fields > CALENDAR_CONTENT_CUT_MASK) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved) && drafting_split_content(event, tail, parts);
}

static bool ticket_row_valid(const calendar_ticket_row *row) {
    if (row->price < 0 || row->per_couple > 1u) return false;
    if (row->en_len > CALENDAR_TICKET_NAME_EN_MAX || row->bg_len > CALENDAR_TICKET_NAME_BG_MAX) return false;
    return drafting_is_zero(row->reserved, sizeof row->reserved);
}

bool drafting_valid_tickets(const calendar_event_tickets_set *event, ev_bytes tail) {
    uint32_t expected = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    if (event->count > CALENDAR_TICKETS_MAX || event->cut > 1u) return false;
    if (!drafting_is_zero(event->reserved, sizeof event->reserved) || !drafting_valid_tail(expected, tail)) return false;
    for (uint8_t index = 0; index < event->count; index++) {
        calendar_ticket_row row;
        memcpy(&row, tail.bytes + (size_t)index * CALENDAR_TICKET_ROW_BYTES, sizeof row);
        if (!ticket_row_valid(&row)) return false;
    }
    return true;
}

static const char IMAGE_SCHEME[] = "https://";
enum { IMAGE_SCHEME_BYTES = sizeof IMAGE_SCHEME - 1u };

static bool image_row_valid(const calendar_image_row *row) {
    if (row->var_len == 0 || row->var_len > CALENDAR_IMAGE_VARIANT_MAX) return false;
    if (row->url_len <= IMAGE_SCHEME_BYTES || row->url_len > CALENDAR_IMAGE_URL_MAX) return false;
    if (row->reserved != 0 || !drafting_is_zero(row->pad, sizeof row->pad)) return false;
    return drafting_valid_variant(row->variant, row->var_len) && memcmp(row->url, IMAGE_SCHEME, IMAGE_SCHEME_BYTES) == 0;
}

bool drafting_valid_images(const calendar_event_images_set *event, ev_bytes tail) {
    uint32_t expected = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    if (event->count > CALENDAR_IMAGES_MAX || event->cut > 1u) return false;
    if (!drafting_is_zero(event->reserved, sizeof event->reserved) || !drafting_valid_tail(expected, tail)) return false;
    for (uint8_t index = 0; index < event->count; index++) {
        calendar_image_row row;
        memcpy(&row, tail.bytes + (size_t)index * CALENDAR_IMAGE_ROW_BYTES, sizeof row);
        if (!image_row_valid(&row)) return false;
    }
    return true;
}
