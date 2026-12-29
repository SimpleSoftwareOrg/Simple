#ifndef SYSTEMS_PICTURES_SHARED_PICTURE_PEOPLE_PICTURE_PEOPLE_H
#define SYSTEMS_PICTURES_SHARED_PICTURE_PEOPLE_PICTURE_PEOPLE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"

enum { PICTURE_PEOPLE_PEOPLE = 128, PICTURE_PEOPLE_APPROVERS = 64, PICTURE_PEOPLE_EMAIL = 64 };

enum { PICTURE_PEOPLE_PERSON_BYTES = 72, PICTURE_PEOPLE_BOOK_BYTES = 9224 };

enum { PICTURE_PEOPLE_NONE = 0, PICTURE_PEOPLE_BRINGS = 1, PICTURE_PEOPLE_APPROVES = 2 };

typedef struct picture_people_person {
    uint32_t number;
    uint8_t active;
    uint8_t role;
    uint8_t approver;
    uint8_t email_bytes;
    char email[PICTURE_PEOPLE_EMAIL];
} picture_people_person;

typedef struct picture_people_book {
    picture_people_person people[PICTURE_PEOPLE_PEOPLE];
    uint32_t unapplied;
    uint32_t reserved;
} picture_people_book;

typedef struct picture_people_state {
    picture_people_book book;
} picture_people_state;

_Static_assert(sizeof(picture_people_person) == PICTURE_PEOPLE_PERSON_BYTES, "a person of the pictures book is 72 bytes");
_Static_assert(sizeof(picture_people_book) == PICTURE_PEOPLE_BOOK_BYTES, "the pictures people book is 9,224 bytes");

extern const ev_module picture_people_module;

__attribute__((warn_unused_result)) uint32_t picture_people_right(const picture_people_book *book, core_str_t email, uint32_t *person);

#endif
