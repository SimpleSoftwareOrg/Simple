#ifndef SYSTEMS_PICTURES_SHARED_NIGHTS_SRC_NIGHTS_INTERNAL_H
#define SYSTEMS_PICTURES_SHARED_NIGHTS_SRC_NIGHTS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/pictures/foreign/pictures_foreign.h"
#include "systems/pictures/shared/nights/nights.h"
#include "systems/pictures/sets/catalog/sets_catalog.h"

typedef struct nights_arrival {
    const uint8_t *event_id;
    int64_t end_s;
    uint8_t part;
} nights_arrival;

__attribute__((warn_unused_result)) bool nights_filled(const uint8_t *bytes, uint32_t length);
void nights_count(uint32_t *counter);
void nights_see(nights_book *book, int64_t time_us);
__attribute__((warn_unused_result)) int64_t nights_seconds(int64_t time_us);
void nights_lost_remember(nights_book *book, const uint8_t *event_id, uint8_t parts);
void nights_lost_forget(nights_book *book, const uint8_t *event_id);
__attribute__((warn_unused_result)) uint8_t nights_lost_take(nights_book *book, const uint8_t *event_id);
__attribute__((warn_unused_result)) nights_night *nights_held(nights_book *book, const uint8_t *event_id);
__attribute__((warn_unused_result)) nights_night *nights_claim(nights_book *book, const nights_arrival *arrival);
__attribute__((warn_unused_result)) nights_night *nights_part(nights_book *book, const uint8_t *event_id, uint8_t part);
void nights_hash(nights_book *book, nights_night *night);

void nights_book_on_event_set(nights_book *book, const ev_head *head, const calendar_event_set *event);
void nights_book_on_named(nights_book *book, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void nights_book_on_removed(nights_book *book, const ev_head *head, const calendar_drop_event *event);
void nights_book_on_series(nights_book *book, const ev_head *head, const calendar_put_event_series *event);
void nights_book_on_content(nights_book *book, const ev_head *head, const calendar_event_content_set *event, ev_bytes tail);
void nights_book_on_images(nights_book *book, const ev_head *head, const calendar_event_images_set *event, ev_bytes tail);
void nights_book_on_ok_given(nights_book *book, const ev_head *head, const sets_ok_given *event, ev_bytes tail);
void nights_book_on_tick(nights_book *book, const ev_head *head, const clock_tick *event);

#endif
