#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_PEOPLE_SRC_SCREENS_PEOPLE_GLUE_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_PEOPLE_SRC_SCREENS_PEOPLE_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/screens/book/screens_people/screens_people.h"
#include "systems/screens/foreign/screens_foreign.h"

void screens_people_book_on_added(screens_people_book *state, const ev_head *head, const people_added *event, ev_bytes tail);
void screens_people_book_on_named(screens_people_book *state, const ev_head *head, const people_named *event, ev_bytes tail);
void screens_people_book_on_email_set(screens_people_book *state, const ev_head *head, const people_email_set *event, ev_bytes tail);
void screens_people_book_on_removed(screens_people_book *state, const ev_head *head, const people_removed *event);
void screens_people_book_on_owners_seeded(screens_people_book *state, const ev_head *head, const people_owners_seeded *event,
                                          ev_bytes tail);

#endif
