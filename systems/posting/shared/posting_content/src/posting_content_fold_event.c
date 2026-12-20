#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static void bump_unapplied_ev(posting_content_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

static uint64_t take_order_ev(posting_content_state *state) {
    if (state->next_order < UINT64_MAX) state->next_order++;
    return state->next_order;
}

static bool event_is_pinned(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        const posting_content_post *post = &state->posts[idx];
        if (post->used != 0 && memcmp(post->event_id, event_id, CALENDAR_ID_BYTES) == 0) return true;
    }
    return false;
}

uint32_t pc_find_event(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used != 0 && memcmp(state->events[idx].event_id, event_id, CALENDAR_ID_BYTES) == 0) {
            return idx;
        }
    }
    return PC_NO_SLOT;
}

uint32_t pc_alloc_event(posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    uint32_t slot = pc_find_event(state, event_id);
    uint32_t best = PC_NO_SLOT;
    uint64_t best_order = UINT64_MAX;
    if (slot != PC_NO_SLOT) return slot;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used == 0) return idx;
    }
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        const posting_content_event *item = &state->events[idx];
        if (event_is_pinned(state, item->event_id)) continue;
        if (item->order < best_order) {
            best_order = item->order;
            best = idx;
        }
    }
    if (best != PC_NO_SLOT) return best;
    if (state->events_dropped < UINT32_MAX) state->events_dropped++;
    return PC_NO_SLOT;
}

static posting_content_event *reset_or_get_event(posting_content_state *state,
                                                 const uint8_t event_id[CALENDAR_ID_BYTES]) {
    uint32_t slot = pc_alloc_event(state, event_id);
    posting_content_event *dest;
    if (slot == PC_NO_SLOT) return NULL;
    dest = &state->events[slot];
    if (dest->used == 0 || memcmp(dest->event_id, event_id, CALENDAR_ID_BYTES) != 0) {
        memset(dest, 0, sizeof *dest);
        memcpy(dest->event_id, event_id, CALENDAR_ID_BYTES);
    }
    dest->order = take_order_ev(state);
    dest->used = 1;
    return dest;
}

void posting_content_book_on_eset(void *raw, const ev_head *head, const calendar_event_set *event) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    (void)head;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->end_utc <= event->start_utc ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        bump_unapplied_ev(state);
        return;
    }
    dest = reset_or_get_event(state, event->event_id);
    if (dest == NULL) return;
    dest->start_utc = event->start_utc;
    dest->end_utc = event->end_utc;
    dest->status = event->status;
    dest->has_core = 1;
}

void posting_content_book_on_ename(void *raw, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    (void)head;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || event->text_bytes > CALENDAR_TEXT_MAX ||
        event->text_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        bump_unapplied_ev(state);
        return;
    }
    dest = reset_or_get_event(state, event->event_id);
    if (dest == NULL) return;
    memset(dest->name, 0, sizeof dest->name);
    if (event->text_bytes > 0 && tail.bytes != NULL) memcpy(dest->name, tail.bytes, event->text_bytes);
    memcpy(&dest->name_len, &event->text_bytes, 1);
    dest->has_name = 1;
}

void posting_content_book_on_edrop(void *raw, const ev_head *head, const calendar_drop_event *event) {
    posting_content_state *state = raw;
    uint32_t slot = pc_find_event(state, event->event_id);
    (void)head;
    if (slot == PC_NO_SLOT) return;
    memset(&state->events[slot], 0, sizeof state->events[slot]);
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
    (void)head;
    if (pc_all_zero(event->event_id, CALENDAR_ID_BYTES) || !content_sum_ok(event, tail.len)) {
        bump_unapplied_ev(state);
        return;
    }
    dest = reset_or_get_event(state, event->event_id);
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
    (void)head;
    if (!tickets_valid(event, tail)) { bump_unapplied_ev(state); return; }
    dest = reset_or_get_event(state, event->event_id);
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
    (void)head;
    if (!images_valid(event, tail)) { bump_unapplied_ev(state); return; }
    dest = reset_or_get_event(state, event->event_id);
    if (dest == NULL) return;
    memset(dest->images, 0, sizeof dest->images);
    if (need > 0) memcpy(dest->images, tail.bytes, need);
    dest->images_count = event->count;
    dest->images_cut = event->cut;
    dest->has_images = 1;
}
