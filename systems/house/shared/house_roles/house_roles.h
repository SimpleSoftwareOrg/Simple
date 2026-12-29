#ifndef SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_HOUSE_ROLES_H
#define SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_HOUSE_ROLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/shared/house_access/house_access.h"

enum { HOUSE_ROLES_PEOPLE = 128, HOUSE_ROLES_OWNERS = 4, HOUSE_ROLES_TEXT = 64, HOUSE_ROLES_OWNER_EMAIL_MIN = 3 };

enum { HOUSE_ROLES_PERSON_BYTES = 160, HOUSE_ROLES_BOOK_BYTES = 20760 };

enum { HOUSE_ROLES_HAS_NAME = 1, HOUSE_ROLES_HAS_EMAIL = 2, HOUSE_ROLES_HAS_ACTIVE = 4 };

typedef struct house_roles_person {
    uint32_t number;
    uint8_t active;
    uint8_t name_bytes;
    uint8_t email_bytes;
    uint8_t held;
    uint64_t name_seq;
    uint64_t email_seq;
    uint64_t active_seq;
    char name[HOUSE_ROLES_TEXT];
    char email[HOUSE_ROLES_TEXT];
} house_roles_person;

typedef struct house_roles_book {
    house_roles_person people[HOUSE_ROLES_PEOPLE];
    char owners[HOUSE_ROLES_OWNERS][HOUSE_ROLES_TEXT];
    uint8_t owner_bytes[HOUSE_ROLES_OWNERS];
    uint32_t owner_count;
    uint32_t unapplied;
    uint32_t owners_held;
    uint64_t owners_seq;
} house_roles_book;

typedef struct house_roles_state {
    house_roles_book book;
} house_roles_state;

_Static_assert(sizeof(house_roles_person) == HOUSE_ROLES_PERSON_BYTES, "a person of the roles book is 160 bytes");
_Static_assert(offsetof(house_roles_person, name) == 32, "house_roles_person.name is at 32");
_Static_assert(sizeof(house_roles_book) == HOUSE_ROLES_BOOK_BYTES, "the roles book is 20,760 bytes");
_Static_assert(offsetof(house_roles_book, owner_bytes) == 20736, "house_roles_book.owner_bytes is at 20,736");
_Static_assert(offsetof(house_roles_book, owners_seq) == 20752, "house_roles_book.owners_seq is at 20,752");

extern const ev_module house_roles_module;

__attribute__((warn_unused_result)) house_caller house_roles_caller(const house_roles_book *book, const call_ticket *ticket);
__attribute__((warn_unused_result)) uint32_t house_roles_by_email(const house_roles_book *book, core_str_t email, uint32_t *person);
__attribute__((warn_unused_result)) core_str_t house_roles_name(const house_roles_book *book, uint32_t person);
__attribute__((warn_unused_result)) bool house_roles_active(const house_roles_book *book, uint32_t person);

#endif
