#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/editorial/draft_text/draft_event_checks.h"
#include "systems/posting/editorial/draft_text/draft_text.h"

bool drafting_apply_core(drafting_event *target, const calendar_event_set *event) {
    if (!drafting_valid_core(event)) return false;
    memcpy(target->event_id, event->event_id, CALENDAR_ID_BYTES);
    target->core = *event;
    target->has_core = 1u;
    target->used = 1u;
    return true;
}

static bool apply_short_text(char dst[CALENDAR_TEXT_MAX], uint8_t *dst_len,
                             const calendar_put_name *event, ev_bytes tail) {
    if (!drafting_valid_short_text(event, tail)) return false;
    memset(dst, 0, CALENDAR_TEXT_MAX);
    if (event->text_bytes > 0) memcpy(dst, tail.bytes, event->text_bytes);
    *dst_len = drafting_u8_of(event->text_bytes);
    return true;
}
bool drafting_apply_name(drafting_event *target, const calendar_put_name *event, ev_bytes tail) {
    return apply_short_text(target->name, &target->name_len, event, tail);
}
bool drafting_apply_slug(drafting_event *target, const calendar_put_name *event, ev_bytes tail) {
    return apply_short_text(target->slug, &target->slug_len, event, tail);
}
static void copy_part(char *dst, size_t cap, const char *src, uint16_t len) {
    memset(dst, 0, cap); if (len > 0) memcpy(dst, src, len);
}
static void store_content_lengths(drafting_event *target, const calendar_event_content_set *event) {
    target->djs_bytes = event->djs_bytes;
    target->description_en_bytes = event->description_en_bytes;
    target->description_bg_bytes = event->description_bg_bytes;
    target->short_description_en_bytes = event->short_description_en_bytes;
    target->short_description_bg_bytes = event->short_description_bg_bytes;
    target->dress_code_bytes = event->dress_code_bytes;
    target->dress_code_bg_bytes = event->dress_code_bg_bytes;
    target->cut_fields = event->cut_fields; target->has_content = 1u;
}
bool drafting_apply_content(drafting_event *target, const calendar_event_content_set *event, ev_bytes tail) {
    drafting_content_parts parts;
    if (!drafting_valid_content(event, tail, &parts)) return false;
    copy_part(target->djs, sizeof target->djs, parts.djs, event->djs_bytes);
    copy_part(target->description_en, sizeof target->description_en, parts.description_en, event->description_en_bytes);
    copy_part(target->description_bg, sizeof target->description_bg, parts.description_bg, event->description_bg_bytes);
    copy_part(target->short_description_en, sizeof target->short_description_en, parts.short_description_en, event->short_description_en_bytes);
    copy_part(target->short_description_bg, sizeof target->short_description_bg, parts.short_description_bg, event->short_description_bg_bytes);
    copy_part(target->dress_code, sizeof target->dress_code, parts.dress_code, event->dress_code_bytes);
    copy_part(target->dress_code_bg, sizeof target->dress_code_bg, parts.dress_code_bg, event->dress_code_bg_bytes);
    store_content_lengths(target, event); return true;
}

bool drafting_apply_tickets(drafting_event *target, const calendar_event_tickets_set *event, ev_bytes tail) {
    uint32_t expected = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    if (!drafting_valid_tickets(event, tail)) return false;
    memset(target->tickets, 0, sizeof target->tickets);
    if (expected > 0) memcpy(target->tickets, tail.bytes, expected);
    target->tickets_count = event->count;
    target->tickets_cut = event->cut;
    target->has_tickets = 1u;
    return true;
}

bool drafting_apply_images(drafting_event *target, const calendar_event_images_set *event, ev_bytes tail) {
    uint32_t expected = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    if (!drafting_valid_images(event, tail)) return false;
    memset(target->images, 0, sizeof target->images);
    if (expected > 0) memcpy(target->images, tail.bytes, expected);
    target->images_count = event->count;
    target->images_cut = event->cut;
    target->has_images = 1u;
    return true;
}
