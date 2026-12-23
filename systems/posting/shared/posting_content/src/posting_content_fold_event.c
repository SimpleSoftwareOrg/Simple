#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_event_texts/posting_event_texts.h"

uint32_t pc_find_event(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used != 0 && memcmp(state->events[idx].event_id, event_id, CALENDAR_ID_BYTES) == 0) return idx;
    }
    return PC_NO_SLOT;
}

static posting_content_event *reset_or_get_event(posting_content_state *state, const ev_head *head, posting_event_fact fact) {
    uint32_t slot;
    posting_content_event *dest;
    fact.source_seq = ev_source_seq(head);
    fact.time_us = head->time_us;
    slot = posting_event_times_take(&state->times, &fact) ? pc_alloc_event(state, &fact) : PC_NO_SLOT;
    if (slot == PC_NO_SLOT) return NULL;
    dest = &state->events[slot];
    if (dest->used == 0 || memcmp(dest->event_id, fact.event_id, CALENDAR_ID_BYTES) != 0) {
        memset(dest, 0, sizeof *dest);
        memcpy(dest->event_id, fact.event_id, CALENDAR_ID_BYTES);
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
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .end_utc = event->end_utc,
                                                                  .kind = POSTING_EVENT_CORE});
    if (dest == NULL) return;
    dest->start_utc = event->start_utc;
    dest->end_utc = event->end_utc;
    dest->status = event->status;
    dest->brand = event->brand;
    dest->extra_brands = event->extra_brands;
    dest->kind = event->kind;
    dest->has_core = 1;
    pc_note_changes(state, head->time_us);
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
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_NAME});
    if (dest == NULL) return;
    pc_store_short_text(dest->name, &dest->name_len, event, tail);
    dest->has_name = 1;
    pc_note_changes(state, head->time_us);
}

void posting_content_book_on_eslug(void *raw, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_event *dest;
    _Static_assert(POSTING_CONTENT_SLUG_BYTES == CALENDAR_TEXT_MAX, "a slug is one calendar text");
    if (!pc_short_text_valid(event, tail)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_SLUG});
    if (dest != NULL) pc_store_short_text(dest->slug, &dest->slug_len, event, tail);
}

_Static_assert(sizeof(calendar_event_content_set) == sizeof(posting_event_texts_head), "the texts keep the calendar's head");
_Static_assert(offsetof(calendar_event_content_set, djs_bytes) == offsetof(posting_event_texts_head, bytes), "seven lengths follow the id");
_Static_assert(offsetof(calendar_event_content_set, cut_fields) == offsetof(posting_event_texts_head, cut_fields), "then the cut texts");
_Static_assert(POSTING_EVENT_TEXTS_CUT_MASK == CALENDAR_CONTENT_CUT_MASK, "one bit for each text");

typedef struct pc_text_rooms {
    posting_event_texts_room room[POSTING_EVENT_TEXTS_COUNT];
} pc_text_rooms;

static pc_text_rooms text_rooms_of(posting_content_event *dest) {
    return (pc_text_rooms){.room = {{dest->djs, sizeof dest->djs},
                                    {dest->description_en, sizeof dest->description_en},
                                    {dest->description_bg, sizeof dest->description_bg},
                                    {dest->short_description_en, sizeof dest->short_description_en},
                                    {dest->short_description_bg, sizeof dest->short_description_bg},
                                    {dest->dress_code, sizeof dest->dress_code},
                                    {dest->dress_code_bg, sizeof dest->dress_code_bg}}};
}

static void put_texts(posting_content_event *dest, const posting_event_texts_head *head, const unsigned char *bytes) {
    pc_text_rooms rooms = text_rooms_of(dest);
    posting_event_texts_put(head, rooms.room, bytes);
    dest->djs_bytes = head->bytes[0];
    dest->description_en_bytes = head->bytes[1];
    dest->description_bg_bytes = head->bytes[2];
    dest->short_description_en_bytes = head->bytes[3];
    dest->short_description_bg_bytes = head->bytes[4];
    dest->dress_code_bytes = head->bytes[5];
    dest->dress_code_bg_bytes = head->bytes[6];
    dest->cut_fields = head->cut_fields;
}

void posting_content_book_on_ebody(void *raw, const ev_head *head, const calendar_event_content_set *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_event_texts_head texts = posting_event_texts_head_of(event);
    pc_text_rooms rooms = text_rooms_of(&state->events[0]);
    posting_content_event *dest;
    if (!posting_event_texts_valid(&texts, rooms.room, tail.len)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_CONTENT});
    if (dest == NULL) return;
    put_texts(dest, &texts, tail.bytes);
    dest->has_content = 1;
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
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_TICKETS});
    if (dest == NULL) return;
    memset(dest->tickets, 0, sizeof dest->tickets);
    if (need > 0 && tail.bytes != NULL) memcpy(dest->tickets, tail.bytes, need);
    dest->tickets_count = event->count;
    dest->tickets_cut = event->cut;
    dest->has_tickets = 1;
}

void posting_content_book_on_eimg(void *raw, const ev_head *head, const calendar_event_images_set *event,
                                  ev_bytes tail) {
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    posting_content_state *state = raw;
    uint32_t need = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    posting_content_event *dest;
    if (!posting_pictures_event_list_valid(&change)) { pc_bump_unapplied(state); return; }
    dest = reset_or_get_event(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_IMAGES});
    if (dest == NULL) return;
    memset(dest->images, 0, sizeof dest->images);
    if (need > 0) memcpy(dest->images, tail.bytes, need);
    dest->images_count = event->count;
    dest->images_cut = event->cut;
    dest->has_images = 1;
}

static void pc_forget_texts(posting_content_event *dest, const posting_event_times *times) {
    static const posting_event_texts_head nothing = {.cut_fields = 0};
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
    put_texts(dest, &nothing, NULL);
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

static void pc_forget_core(posting_content_event *dest) {
    dest->has_core = 0;
    dest->status = 0;
    dest->brand = 0;
    dest->extra_brands = 0;
    dest->kind = 0;
    dest->start_utc = 0;
    dest->end_utc = 0;
}

void posting_content_book_on_edrop(void *raw, const ev_head *head, const calendar_drop_event *event) {
    posting_content_state *state = raw;
    posting_event_fact fact = {.event_id = event->event_id, .source_seq = ev_source_seq(head), .time_us = head->time_us,
                               .kind = POSTING_EVENT_REMOVED};
    uint32_t slot = pc_find_event(state, event->event_id);
    posting_content_event *dest;
    if (!posting_event_times_take(&state->times, &fact) || slot == PC_NO_SLOT) return;
    dest = &state->events[slot];
    pc_forget_texts(dest, &state->times);
    pc_forget_rows(dest, &state->times);
    if (posting_event_times_holds(&state->times, event->event_id, POSTING_EVENT_CORE)) return;
    pc_forget_core(dest);
    if (dest->has_name == 0 && dest->slug_len == 0 && dest->has_content == 0 && dest->has_tickets == 0 &&
        dest->has_images == 0) {
        memset(dest, 0, sizeof *dest);
    }
}

void posting_content_book_on_tick(void *raw, const ev_head *head, const clock_tick *event) {
    posting_content_state *state = raw;
    if (event != NULL) posting_event_times_tick(&state->times, head->time_us);
}
