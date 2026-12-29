#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_PEOPLE_SCREENS_PEOPLE_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_PEOPLE_SCREENS_PEOPLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"

enum { SCREENS_PEOPLE_PEOPLE = 128, SCREENS_PEOPLE_OWNERS = 4, SCREENS_PEOPLE_TEXT = 64, SCREENS_PEOPLE_OWNER_EMAIL_MIN = 3 };

enum { SCREENS_PEOPLE_PERSON_BYTES = 160, SCREENS_PEOPLE_BOOK_BYTES = 20760 };

enum { SCREENS_PEOPLE_HAS_NAME = 1, SCREENS_PEOPLE_HAS_EMAIL = 2, SCREENS_PEOPLE_HAS_ACTIVE = 4 };

typedef struct screens_people_person {
    uint32_t number;
    uint8_t active;
    uint8_t name_bytes;
    uint8_t email_bytes;
    uint8_t held;
    uint64_t name_seq;
    uint64_t email_seq;
    uint64_t active_seq;
    char name[SCREENS_PEOPLE_TEXT];
    char email[SCREENS_PEOPLE_TEXT];
} screens_people_person;

typedef struct screens_people_book {
    screens_people_person people[SCREENS_PEOPLE_PEOPLE];
    char owners[SCREENS_PEOPLE_OWNERS][SCREENS_PEOPLE_TEXT];
    uint8_t owner_bytes[SCREENS_PEOPLE_OWNERS];
    uint32_t owner_count;
    uint32_t unapplied;
    uint32_t owners_held;
    uint64_t owners_seq;
} screens_people_book;

typedef struct screens_people_state {
    screens_people_book book;
} screens_people_state;

_Static_assert(sizeof(screens_people_person) == SCREENS_PEOPLE_PERSON_BYTES, "a person of the book is 160 bytes");
_Static_assert(sizeof(screens_people_book) == SCREENS_PEOPLE_BOOK_BYTES, "the people book is 20,760 bytes");

extern const ev_module screens_people_module;

__attribute__((warn_unused_result)) bool screens_people_owns(const screens_people_book *book, uint32_t person);
__attribute__((warn_unused_result)) core_str_t screens_people_name(const screens_people_book *book, uint32_t person);

#endif
