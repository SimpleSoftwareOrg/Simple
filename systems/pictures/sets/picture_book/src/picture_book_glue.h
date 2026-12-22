#ifndef SYSTEMS_PICTURES_SETS_PICTURE_BOOK_SRC_PICTURE_BOOK_GLUE_H
#define SYSTEMS_PICTURES_SETS_PICTURE_BOOK_SRC_PICTURE_BOOK_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/pictures/foreign/pictures_foreign.h"
#include "systems/pictures/sets/picture_book/picture_book.h"

void picture_book_book_on_attached(picture_book_book *state, const ev_head *head, const sets_attached *event);
void picture_book_book_on_ok_given(picture_book_book *state, const ev_head *head, const sets_ok_given *event, ev_bytes tail);
void picture_book_book_on_ok_taken_back(picture_book_book *state, const ev_head *head, const sets_ok_taken_back *event);
void picture_book_book_on_note_set(picture_book_book *state, const ev_head *head, const sets_note_set *event, ev_bytes tail);
void picture_book_book_on_size_waived(picture_book_book *state, const ev_head *head, const sets_size_waived *event);
void picture_book_book_on_event_set(picture_book_book *state, const ev_head *head, const calendar_event_set *event);

#endif
