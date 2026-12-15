#ifndef SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_HOUSE_ROLES_H
#define SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_HOUSE_ROLES_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/shared/house_access/house_access.h"

enum { HOUSE_ROLES_PEOPLE = 128, HOUSE_ROLES_OWNERS = 4, HOUSE_ROLES_TEXT = 64, HOUSE_ROLES_OWNER_EMAIL_MIN = 3 };

enum { HOUSE_ROLES_PERSON_BYTES = 136, HOUSE_ROLES_BOOK_BYTES = 17680 };

typedef struct house_roles_person {
    uint32_t number;
    uint8_t active;
    uint8_t name_bytes;
    uint8_t email_bytes;
    uint8_t reserved;
    char name[HOUSE_ROLES_TEXT];
    char email[HOUSE_ROLES_TEXT];
} house_roles_person;

typedef struct house_roles_book {
    house_roles_person people[HOUSE_ROLES_PEOPLE];
    char owners[HOUSE_ROLES_OWNERS][HOUSE_ROLES_TEXT];
    uint8_t owner_bytes[HOUSE_ROLES_OWNERS];
    uint32_t owner_count;
    uint32_t unapplied;
    uint32_t reserved;
} house_roles_book;

typedef struct house_roles_state {
    house_roles_book book;
} house_roles_state;

_Static_assert(sizeof(house_roles_person) == HOUSE_ROLES_PERSON_BYTES, "a person of the roles book is 136 bytes");
_Static_assert(offsetof(house_roles_person, name) == 8, "house_roles_person.name is at 8");
_Static_assert(sizeof(house_roles_book) == HOUSE_ROLES_BOOK_BYTES, "the roles book is 17,680 bytes");
_Static_assert(offsetof(house_roles_book, owner_bytes) == 17664, "house_roles_book.owner_bytes is at 17,664");

extern const ev_module house_roles_module;

house_caller house_roles_caller(const house_roles_book *book, const call_ticket *ticket);
core_str_t house_roles_name(const house_roles_book *book, uint32_t person);

#endif
