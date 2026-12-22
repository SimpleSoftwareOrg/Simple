#ifndef SYSTEMS_PICTURES_SHARED_PICTURE_PEOPLE_SRC_PICTURE_PEOPLE_INTERNAL_H
#define SYSTEMS_PICTURES_SHARED_PICTURE_PEOPLE_SRC_PICTURE_PEOPLE_INTERNAL_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/pictures/foreign/pictures_foreign.h"
#include "systems/pictures/shared/picture_people/picture_people.h"

void picture_people_book_on_added(picture_people_book *book, const ev_head *head, const people_added *event, ev_bytes tail);
void picture_people_book_on_email_set(picture_people_book *book, const ev_head *head, const people_email_set *event, ev_bytes tail);
void picture_people_book_on_removed(picture_people_book *book, const ev_head *head, const people_removed *event);
void picture_people_book_on_approver(picture_people_book *book, const ev_head *head, const editorial_posting_approver_set *event);
void picture_people_book_on_editor(picture_people_book *book, const ev_head *head, const editorial_posting_editor_set *event);

#endif
