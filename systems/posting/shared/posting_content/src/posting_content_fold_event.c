#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

uint32_t pc_find_event(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used != 0 && memcmp(state->events[idx].event_id, event_id, CALENDAR_ID_BYTES) == 0) return idx;
    }
    return PC_NO_SLOT;
}

static posting_content_event *reset_or_get_event(posting_content_state *state, const posting_event_fact *fact) {
    uint32_t slot = posting_event_times_take(&state->times, fact) ? pc_alloc_event(state, fact) : PC_NO_SLOT;
    posting_content_event *dest;
    if (slot == PC_NO_SLOT) return NULL;
    dest = &state->events[slot];
    if (dest->used == 0 || memcmp(dest->event_id, fact->event_id, CALENDAR_ID_BYTES) != 0) {
        memset(dest, 0, sizeof *dest);
        memcpy(dest->event_id, fact->event_id, CALENDAR_ID_BYTES);
    }
    dest->order = pc_take_order(state);
    dest->used = 1;
    return dest;
}

void posting_content_book_on_eset(void *raw, const ev_head *head, const calendar_event_set *event) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->end_utc <= event->start_utc ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    dest = reset_or_get_event(state, &(const posting_event_fact){.event_id = event->event_id, .time_us = head->time_us,
                                                                .end_utc = event->end_utc, .kind = POSTING_EVENT_CORE});
    if (dest == NULL) return;
    dest->start_utc = event->start_utc;
    dest->end_utc = event->end_utc;
    dest->status = event->status;
    dest->has_core = 1;
}

static bool pc_short_text_valid(const calendar_put_name *event, ev_bytes tail) {
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->text_bytes > CALENDAR_TEXT_MAX) return false;
    return event->text_bytes == tail.len && pc_all_zero(event->reserved, sizeof event->reserved);
}

static void pc_store_short_text(char dest[CALENDAR_TEXT_MAX], uint8_t *dest_len, const calendar_put_name *event,
                                ev_bytes tail) {
    memset(dest, 0, CALENDAR_TEXT_MAX);
    if (event->text_bytes > 0 && tail.bytes != NULL) memcpy(dest, tail.bytes, event->text_bytes);
    memcpy(dest_len, &event->text_bytes, 1);
}

void posting_content_book_on_ename(void *raw, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    if (!pc_short_text_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, &(const posting_event_fact){.event_id = event->event_id, .time_us = head->time_us,
                                                                .kind = POSTING_EVENT_NAME});
    if (dest == NULL) return;
    pc_store_short_text(dest->name, &dest->name_len, event, tail);
    dest->has_name = 1;
}

void posting_content_book_on_eslug(void *raw, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    _Static_assert(POSTING_CONTENT_SLUG_BYTES == CALENDAR_TEXT_MAX, "a slug is one calendar text");
    if (!pc_short_text_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, &(const posting_event_fact){.event_id = event->event_id, .time_us = head->time_us,
                                                                .kind = POSTING_EVENT_SLUG});
    if (dest != NULL) pc_store_short_text(dest->slug, &dest->slug_len, event, tail);
}

static bool content_sum_ok(const calendar_event_content_set *event, uint32_t tail_len) {
    uint32_t sum = (uint32_t)event->djs_bytes + event->description_en_bytes + event->description_bg_bytes +
                   event->short_description_en_bytes + event->short_description_bg_bytes +
                   event->dress_code_bytes + event->dress_code_bg_bytes;
    uint32_t mask = CALENDAR_CONTENT_CUT_MASK;
    if (event->djs_bytes > CALENDAR_DJS_MAX || event->description_en_bytes > CALENDAR_DESCRIPTION_EN_MAX ||
        event->description_bg_bytes > CALENDAR_DESCRIPTION_BG_MAX) {
        return false;
    }
    if (event->short_description_en_bytes > CALENDAR_SHORT_DESCRIPTION_EN_MAX ||
        event->short_description_bg_bytes > CALENDAR_SHORT_DESCRIPTION_BG_MAX ||
        event->dress_code_bytes > CALENDAR_DRESS_CODE_MAX ||
        event->dress_code_bg_bytes > CALENDAR_DRESS_CODE_BG_MAX) {
        return false;
    }
    if (((uint32_t)event->cut_fields & ~mask) != 0u) return false;
    return sum == tail_len && pc_all_zero(event->reserved, sizeof event->reserved);
}

typedef struct pc_copy_cursor {
    const unsigned char *src;
    uint32_t offset;
} pc_copy_cursor;

static void copy_part(char *dst, size_t cap, pc_copy_cursor *cursor, uint16_t len) {
    memset(dst, 0, cap);
    if (len > 0 && cursor->src != NULL) memcpy(dst, cursor->src + cursor->offset, len);
    cursor->offset += len;
}

static void copy_content_lens(posting_content_event *dest, const calendar_event_content_set *event) {
    dest->djs_bytes = event->djs_bytes;
    dest->description_en_bytes = event->description_en_bytes;
    dest->description_bg_bytes = event->description_bg_bytes;
    dest->short_description_en_bytes = event->short_description_en_bytes;
    dest->short_description_bg_bytes = event->short_description_bg_bytes;
    dest->dress_code_bytes = event->dress_code_bytes;
    dest->dress_code_bg_bytes = event->dress_code_bg_bytes;
    dest->cut_fields = event->cut_fields;
    dest->has_content = 1;
}

static void copy_content_parts(posting_content_event *dest, const calendar_event_content_set *event,
                               const unsigned char *bytes) {
    pc_copy_cursor cursor = {.src = bytes, .offset = 0};
    copy_part(dest->djs, sizeof dest->djs, &cursor, event->djs_bytes);
    copy_part(dest->description_en, sizeof dest->description_en, &cursor, event->description_en_bytes);
    copy_part(dest->description_bg, sizeof dest->description_bg, &cursor, event->description_bg_bytes);
    copy_part(dest->short_description_en, sizeof dest->short_description_en, &cursor,
              event->short_description_en_bytes);
    copy_part(dest->short_description_bg, sizeof dest->short_description_bg, &cursor,
              event->short_description_bg_bytes);
    copy_part(dest->dress_code, sizeof dest->dress_code, &cursor, event->dress_code_bytes);
    copy_part(dest->dress_code_bg, sizeof dest->dress_code_bg, &cursor, event->dress_code_bg_bytes);
    copy_content_lens(dest, event);
}

void posting_content_book_on_ebody(void *raw, const ev_head *head, const calendar_event_content_set *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || !content_sum_ok(event, tail.len)) {
        pc_bump_unapplied(state);
        return;
    }
    dest = reset_or_get_event(state, &(const posting_event_fact){.event_id = event->event_id, .time_us = head->time_us,
                                                                .kind = POSTING_EVENT_CONTENT});
    if (dest == NULL) return;
    copy_content_parts(dest, event, tail.bytes);
}

static bool tickets_valid(const calendar_event_tickets_set *event, ev_bytes tail) {
    uint32_t need = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->count > CALENDAR_TICKETS_MAX) return false;
    if (event->cut > 1 || need != tail.len) return false;
    return pc_all_zero(event->reserved, sizeof event->reserved);
}

void posting_content_book_on_etix(void *raw, const ev_head *head, const calendar_event_tickets_set *event,
                                  ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t need = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    posting_content_event *dest;
    if (!tickets_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, &(const posting_event_fact){.event_id = event->event_id, .time_us = head->time_us,
                                                                .kind = POSTING_EVENT_TICKETS});
    if (dest == NULL) return;
    memset(dest->tickets, 0, sizeof dest->tickets);
    if (need > 0 && tail.bytes != NULL) memcpy(dest->tickets, tail.bytes, need);
    dest->tickets_count = event->count;
    dest->tickets_cut = event->cut;
    dest->has_tickets = 1;
}

static bool image_rows_ok(ev_bytes tail, uint8_t count) {
    calendar_image_row row;
    for (uint8_t idx = 0; idx < count; idx++) {
        size_t offset = (size_t)idx * CALENDAR_IMAGE_ROW_BYTES;
        memcpy(&row, tail.bytes + offset, sizeof row);
        if (!pc_valid_variant(row.variant, row.var_len)) return false;
        if (!pc_valid_https_url(row.url, row.url_len, CALENDAR_IMAGE_URL_MAX)) return false;
    }
    return true;
}

static bool images_valid(const calendar_event_images_set *event, ev_bytes tail) {
    uint32_t need = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->count > CALENDAR_IMAGES_MAX) return false;
    if (event->cut > 1 || need != tail.len) return false;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) return false;
    return need == 0 || (tail.bytes != NULL && image_rows_ok(tail, event->count));
}

void posting_content_book_on_eimg(void *raw, const ev_head *head, const calendar_event_images_set *event,
                                  ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t need = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    posting_content_event *dest;
    if (!images_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, &(const posting_event_fact){.event_id = event->event_id, .time_us = head->time_us,
                                                                .kind = POSTING_EVENT_IMAGES});
    if (dest == NULL) return;
    memset(dest->images, 0, sizeof dest->images);
    if (need > 0) memcpy(dest->images, tail.bytes, need);
    dest->images_count = event->count;
    dest->images_cut = event->cut;
    dest->has_images = 1;
}

static void pc_forget_texts(posting_content_event *dest, const posting_event_times *times) {
    static const calendar_event_content_set nothing = {.djs_bytes = 0};
    if (!posting_event_times_holds(times, dest->event_id, POSTING_EVENT_NAME)) {
        memset(dest->name, 0, sizeof dest->name);
        dest->name_len = 0;
        dest->has_name = 0;
    }
    if (!posting_event_times_holds(times, dest->event_id, POSTING_EVENT_SLUG)) {
        memset(dest->slug, 0, sizeof dest->slug);
        dest->slug_len = 0;
    }
    if (posting_event_times_holds(times, dest->event_id, POSTING_EVENT_CONTENT)) return;
    copy_content_parts(dest, &nothing, NULL);
    dest->has_content = 0;
}

static void pc_forget_rows(posting_content_event *dest, const posting_event_times *times) {
    if (!posting_event_times_holds(times, dest->event_id, POSTING_EVENT_TICKETS)) {
        memset(dest->tickets, 0, sizeof dest->tickets);
        dest->tickets_count = 0;
        dest->tickets_cut = 0;
        dest->has_tickets = 0;
    }
    if (posting_event_times_holds(times, dest->event_id, POSTING_EVENT_IMAGES)) return;
    memset(dest->images, 0, sizeof dest->images);
    dest->images_count = 0;
    dest->images_cut = 0;
    dest->has_images = 0;
}

void posting_content_book_on_edrop(void *raw, const ev_head *head, const calendar_drop_event *event) {
    posting_content_state *state = raw;
    posting_event_fact fact = {.event_id = event->event_id, .time_us = head->time_us, .kind = POSTING_EVENT_REMOVED};
    uint32_t slot = pc_find_event(state, event->event_id);
    posting_content_event *dest;
    if (!posting_event_times_take(&state->times, &fact) || slot == PC_NO_SLOT) return;
    dest = &state->events[slot];
    pc_forget_texts(dest, &state->times);
    pc_forget_rows(dest, &state->times);
    if (posting_event_times_holds(&state->times, event->event_id, POSTING_EVENT_CORE)) return;
    dest->has_core = 0;
    dest->status = 0;
    dest->start_utc = 0;
    dest->end_utc = 0;
    if (dest->has_name == 0 && dest->slug_len == 0 && dest->has_content == 0 && dest->has_tickets == 0 &&
        dest->has_images == 0) {
        memset(dest, 0, sizeof *dest);
    }
}

void posting_content_book_on_tick(void *raw, const ev_head *head, const clock_tick *event) {
    posting_content_state *state = raw;
    if (event != NULL) posting_event_times_see(&state->times, head->time_us);
}
