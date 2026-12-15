#ifndef SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_SRC_HOUSE_ROLES_GLUE_H
#define SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_SRC_HOUSE_ROLES_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

void house_roles_book_on_added(house_roles_book *state, const ev_head *head, const people_added *event, ev_bytes tail);
void house_roles_book_on_named(house_roles_book *state, const ev_head *head, const people_named *event, ev_bytes tail);
void house_roles_book_on_email_set(house_roles_book *state, const ev_head *head, const people_email_set *event, ev_bytes tail);
void house_roles_book_on_removed(house_roles_book *state, const ev_head *head, const people_removed *event);
void house_roles_book_on_owners_seeded(house_roles_book *state, const ev_head *head, const people_owners_seeded *event,
                                       ev_bytes tail);

#endif
