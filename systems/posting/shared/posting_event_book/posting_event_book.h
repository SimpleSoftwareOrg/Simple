#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_BOOK_POSTING_EVENT_BOOK_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_BOOK_POSTING_EVENT_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_event_texts/posting_event_texts.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"

enum {
    POSTING_EVENT_BOOK_ROWS = POSTING_EVENT_SEATS,
    POSTING_EVENT_BOOK_ID_BYTES = 16,
    POSTING_EVENT_BOOK_NAME_MAX = 56,
    POSTING_EVENT_BOOK_DJS_MAX = 1024,
    POSTING_EVENT_BOOK_LONG_EN_MAX = 4096,
    POSTING_EVENT_BOOK_LONG_BG_MAX = 8192,
    POSTING_EVENT_BOOK_SHORT_EN_MAX = 512,
    POSTING_EVENT_BOOK_SHORT_BG_MAX = 1024,
    POSTING_EVENT_BOOK_DRESS_MAX = 256,
    POSTING_EVENT_BOOK_DRESS_BG_MAX = 512,
    POSTING_EVENT_BOOK_TICKETS = 16,
    POSTING_EVENT_BOOK_TICKET_EN_MAX = 64,
    POSTING_EVENT_BOOK_TICKET_BG_MAX = 128,
    POSTING_EVENT_BOOK_TICKET_BYTES = 208,
    POSTING_EVENT_BOOK_IMAGES = POSTING_PICTURES_PER_EVENT
};

typedef struct posting_event_ticket {
    int64_t price;
    uint8_t per_couple;
    uint8_t en_len;
    uint8_t bg_len;
    uint8_t reserved[5];
    char name_en[POSTING_EVENT_BOOK_TICKET_EN_MAX];
    char name_bg[POSTING_EVENT_BOOK_TICKET_BG_MAX];
} posting_event_ticket;

typedef struct posting_event_book_event {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint64_t order;
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    uint8_t name_len;
    uint8_t status;
    uint8_t has_core;
    uint8_t has_name;
    uint8_t has_content;
    uint8_t has_tickets;
    uint8_t has_images;
    uint8_t tickets_count;
    uint8_t tickets_cut;
    uint8_t images_count;
    uint8_t images_cut;
    uint8_t used;
    uint8_t slug_len;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t kind;
    char name[POSTING_EVENT_BOOK_NAME_MAX];
    char slug[POSTING_EVENT_BOOK_NAME_MAX];
    char djs[POSTING_EVENT_BOOK_DJS_MAX];
    char description_en[POSTING_EVENT_BOOK_LONG_EN_MAX];
    char description_bg[POSTING_EVENT_BOOK_LONG_BG_MAX];
    char short_description_en[POSTING_EVENT_BOOK_SHORT_EN_MAX];
    char short_description_bg[POSTING_EVENT_BOOK_SHORT_BG_MAX];
    char dress_code[POSTING_EVENT_BOOK_DRESS_MAX];
    char dress_code_bg[POSTING_EVENT_BOOK_DRESS_BG_MAX];
    posting_event_ticket tickets[POSTING_EVENT_BOOK_TICKETS];
    posting_pictures_image images[POSTING_EVENT_BOOK_IMAGES];
} posting_event_book_event;

typedef struct posting_event_book_rows {
    const void *rows;
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} posting_event_book_rows;

typedef struct posting_event_book_seats {
    const posting_event_book_event *events;
    const posting_event_times *times;
    const posting_book_post *posts;
    uint32_t *dropped;
} posting_event_book_seats;

_Static_assert(sizeof(posting_event_ticket) == POSTING_EVENT_BOOK_TICKET_BYTES, "posting_event_ticket is 208 bytes");

__attribute__((warn_unused_result)) uint32_t posting_event_book_find(const posting_event_book_event *events,
                                                                     const uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t posting_event_book_place(const posting_event_book_seats *seats, const posting_event_fact *fact);
__attribute__((warn_unused_result)) uint32_t posting_event_book_count(const posting_event_book_event *events);
void posting_event_book_open(posting_event_book_event *event, const uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES], uint64_t order);
__attribute__((warn_unused_result)) bool posting_event_book_texts_fit(posting_event_book_event *event, const posting_event_texts_head *head,
                                                                      uint32_t tail_bytes);
__attribute__((warn_unused_result)) posting_route_subject posting_event_book_subject(const posting_event_book_event *events, const posting_book_post *post);
__attribute__((warn_unused_result)) bool posting_event_book_has_event_of(const posting_event_book_event *events, const posting_book_post *post);
void posting_event_book_put_texts(posting_event_book_event *event, const posting_event_texts_head *head, const unsigned char *bytes);
void posting_event_book_put_tickets(posting_event_book_event *event, const posting_event_book_rows *tickets);
void posting_event_book_put_images(posting_event_book_event *event, const posting_event_book_rows *images);
void posting_event_book_forget(posting_event_book_event *event, const posting_event_times *times);

#endif
