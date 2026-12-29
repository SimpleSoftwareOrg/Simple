#ifndef SYSTEMS_PICTURES_SETS_PICTURE_BOOK_SRC_PICTURE_BOOK_INTERNAL_H
#define SYSTEMS_PICTURES_SETS_PICTURE_BOOK_SRC_PICTURE_BOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/pictures/sets/picture_book/picture_book.h"

__attribute__((warn_unused_result)) bool picture_book_filled(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool picture_book_same_hash(const uint8_t *left, const uint8_t *right);
__attribute__((warn_unused_result)) bool picture_book_size_valid(uint8_t size);
__attribute__((warn_unused_result)) bool picture_book_subject_valid(uint8_t kind, const uint8_t *subject);
__attribute__((warn_unused_result)) bool picture_book_span_end(uint8_t kind, const uint8_t *subject, int64_t *end_s);
__attribute__((warn_unused_result)) bool picture_book_attached_valid(const sets_attached *event);
__attribute__((warn_unused_result)) bool picture_book_ok_valid(const sets_ok_given *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool picture_book_record_valid(const sets_ok_record *record);

__attribute__((warn_unused_result)) int64_t picture_book_seconds(int64_t time_us);

__attribute__((warn_unused_result)) picture_book_set *picture_book_held(picture_book_book *book, uint8_t kind, const uint8_t *subject);
__attribute__((warn_unused_result)) picture_book_set *picture_book_take(picture_book_book *book, picture_book_subject subject, int64_t now_us);
__attribute__((warn_unused_result)) picture_book_set *picture_book_over_with_note(picture_book_book *book, int64_t now_us);
void picture_book_tidy(picture_book_set *set);
void picture_book_drop_note(picture_book_book *book, picture_book_set *set);
__attribute__((warn_unused_result)) picture_book_place *picture_book_held_place(picture_book_set *set, uint8_t size);
__attribute__((warn_unused_result)) picture_book_place *picture_book_take_place(picture_book_set *set, uint8_t size);
__attribute__((warn_unused_result)) const picture_book_end *picture_book_end_of(const picture_book_book *book, const uint8_t *event_id);

#endif
