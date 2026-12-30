#include <string.h>

#include "systems/posting/shared/posting_event_book/posting_event_book.h"

enum {
    EVENT_TEXT_DJS = 0,
    EVENT_TEXT_DESCRIPTION_EN,
    EVENT_TEXT_DESCRIPTION_BG,
    EVENT_TEXT_SHORT_DESCRIPTION_EN,
    EVENT_TEXT_SHORT_DESCRIPTION_BG,
    EVENT_TEXT_DRESS_CODE,
    EVENT_TEXT_DRESS_CODE_BG,
    EVENT_TEXT_COUNT
};

_Static_assert(EVENT_TEXT_COUNT == POSTING_EVENT_TEXTS_COUNT, "every text has its room");

typedef struct event_text_rooms {
    posting_event_texts_room room[POSTING_EVENT_TEXTS_COUNT];
} event_text_rooms;

static event_text_rooms text_rooms_of(posting_event_book_event *dest) {
    return (event_text_rooms){.room = {
        [EVENT_TEXT_DJS] = {dest->djs, sizeof dest->djs},
        [EVENT_TEXT_DESCRIPTION_EN] = {dest->description_en, sizeof dest->description_en},
        [EVENT_TEXT_DESCRIPTION_BG] = {dest->description_bg, sizeof dest->description_bg},
        [EVENT_TEXT_SHORT_DESCRIPTION_EN] = {dest->short_description_en, sizeof dest->short_description_en},
        [EVENT_TEXT_SHORT_DESCRIPTION_BG] = {dest->short_description_bg, sizeof dest->short_description_bg},
        [EVENT_TEXT_DRESS_CODE] = {dest->dress_code, sizeof dest->dress_code},
        [EVENT_TEXT_DRESS_CODE_BG] = {dest->dress_code_bg, sizeof dest->dress_code_bg},
    }};
}

bool posting_event_book_texts_fit(posting_event_book_event *event, const posting_event_texts_head *head, uint32_t tail_bytes) {
    event_text_rooms rooms = text_rooms_of(event);
    return posting_event_texts_valid(head, rooms.room, tail_bytes);
}

void posting_event_book_put_texts(posting_event_book_event *event, const posting_event_texts_head *head, const unsigned char *bytes) {
    event_text_rooms rooms = text_rooms_of(event);
    posting_event_texts_put(head, rooms.room, bytes);
    event->djs_bytes = head->bytes[EVENT_TEXT_DJS];
    event->description_en_bytes = head->bytes[EVENT_TEXT_DESCRIPTION_EN];
    event->description_bg_bytes = head->bytes[EVENT_TEXT_DESCRIPTION_BG];
    event->short_description_en_bytes = head->bytes[EVENT_TEXT_SHORT_DESCRIPTION_EN];
    event->short_description_bg_bytes = head->bytes[EVENT_TEXT_SHORT_DESCRIPTION_BG];
    event->dress_code_bytes = head->bytes[EVENT_TEXT_DRESS_CODE];
    event->dress_code_bg_bytes = head->bytes[EVENT_TEXT_DRESS_CODE_BG];
    event->cut_fields = head->cut_fields;
}

void posting_event_book_put_tickets(posting_event_book_event *event, const posting_event_book_rows *tickets) {
    memset(event->tickets, 0, sizeof event->tickets);
    if (tickets->count > 0 && tickets->rows != NULL) memcpy(event->tickets, tickets->rows, tickets->count * sizeof event->tickets[0]);
    event->tickets_count = tickets->count;
    event->tickets_cut = tickets->cut;
    event->has_tickets = 1;
}

void posting_event_book_put_images(posting_event_book_event *event, const posting_event_book_rows *images) {
    memset(event->images, 0, sizeof event->images);
    if (images->count > 0) memcpy(event->images, images->rows, images->count * sizeof event->images[0]);
    event->images_count = images->count;
    event->images_cut = images->cut;
    event->has_images = 1;
}

static void forget_texts(posting_event_book_event *dest, const posting_event_times *times) {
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
    posting_event_book_put_texts(dest, &nothing, NULL);
    dest->has_content = 0;
}

static void forget_rows(posting_event_book_event *dest, const posting_event_times *times) {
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

static void forget_core(posting_event_book_event *dest) {
    dest->has_core = 0;
    dest->status = 0;
    dest->brand = 0;
    dest->extra_brands = 0;
    dest->kind = 0;
    dest->start_utc = 0;
    dest->end_utc = 0;
}

static bool holds_nothing(const posting_event_book_event *event) {
    return event->has_name == 0 && event->slug_len == 0 && event->has_content == 0 && event->has_tickets == 0 && event->has_images == 0;
}

void posting_event_book_forget(posting_event_book_event *event, const posting_event_times *times) {
    forget_texts(event, times);
    forget_rows(event, times);
    if (posting_event_times_holds(times, event->event_id, POSTING_EVENT_CORE)) return;
    forget_core(event);
    if (holds_nothing(event)) memset(event, 0, sizeof *event);
}
