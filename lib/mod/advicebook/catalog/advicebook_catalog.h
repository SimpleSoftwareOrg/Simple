#ifndef LIB_MOD_ADVICEBOOK_CATALOG_ADVICEBOOK_CATALOG_H
#define LIB_MOD_ADVICEBOOK_CATALOG_ADVICEBOOK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    ADVICEBOOK_FOUND_BYTES = 64,
    ADVICEBOOK_MADE_BYTES = 80,
    ADVICEBOOK_ANSWERED_BYTES = 32,
    ADVICEBOOK_GONE_BYTES = 32,
    ADVICEBOOK_NAME_MOST = 64,
    ADVICEBOOK_TEXT_MOST = 512,
    ADVICEBOOK_PEOPLE_LEAST = 5,
    ADVICEBOOK_PEOPLE_MOST = 65536,
    ADVICEBOOK_DAY_LAST = 2932896
};

enum {
    ADVICEBOOK_NOT_USED = 1,
    ADVICEBOOK_NEVER_VISIBLE = 2,
    ADVICEBOOK_TAPS_LEAD_NOWHERE = 3,
    ADVICEBOOK_SLOW = 4,
    ADVICEBOOK_BROKEN_OFF = 5
};

enum { ADVICEBOOK_USES_COUNTED = 1, ADVICEBOOK_USES_ONLY_RARE = 2 };

enum { ADVICEBOOK_PEOPLE_COUNTED = 1, ADVICEBOOK_PEOPLE_FEW = 2, ADVICEBOOK_PEOPLE_NOT_COUNTED = 3 };

enum { ADVICEBOOK_MAKE_A_REQUEST = 1, ADVICEBOOK_RARE_BUT_NEEDED = 2, ADVICEBOOK_NOT_NOW = 3 };

enum { ADVICEBOOK_ELEMENT_GONE = 1, ADVICEBOOK_USED_NOW = 2 };

typedef struct advicebook_figures {
    uint32_t opens;
    uint32_t sessions;
    uint32_t uses;
    uint32_t most_people_on_one_day;
    uint32_t first_day;
    uint32_t last_day;
    uint16_t days_used;
    uint16_t screen_bytes;
    uint16_t element_bytes;
    uint16_t sentence_bytes;
    uint8_t kind;
    uint8_t uses_known;
    uint8_t people_known;
    uint8_t spare_byte;
    uint32_t project;
    uint32_t version;
    uint32_t spare_number;
    uint32_t cases;
    uint32_t cases_of;
    uint64_t spare_whole;
} advicebook_figures;

typedef struct advicebook_found {
    advicebook_figures figures;
} advicebook_found;

typedef struct advicebook_made {
    uint64_t number;
    uint64_t digest;
    advicebook_figures figures;
} advicebook_made;

typedef struct advicebook_answered {
    uint64_t number;
    uint32_t person;
    uint8_t answer;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint64_t spare_first;
    uint64_t spare_second;
} advicebook_answered;

typedef struct advicebook_gone {
    uint64_t number;
    uint8_t why;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint32_t spare_number;
    uint64_t spare_first;
    uint64_t spare_second;
} advicebook_gone;

_Static_assert(sizeof(advicebook_found) == ADVICEBOOK_FOUND_BYTES, "advicebook_found is 64 bytes");
_Static_assert(sizeof(advicebook_figures) == ADVICEBOOK_FOUND_BYTES, "advicebook_figures is 64 bytes");
_Static_assert(offsetof(advicebook_figures, sessions) == 4, "advicebook_figures.sessions is at 4");
_Static_assert(offsetof(advicebook_figures, uses) == 8, "advicebook_figures.uses is at 8");
_Static_assert(offsetof(advicebook_figures, most_people_on_one_day) == 12, "advicebook_figures.most_people_on_one_day is at 12");
_Static_assert(offsetof(advicebook_figures, first_day) == 16, "advicebook_figures.first_day is at 16");
_Static_assert(offsetof(advicebook_figures, last_day) == 20, "advicebook_figures.last_day is at 20");
_Static_assert(offsetof(advicebook_figures, days_used) == 24, "advicebook_figures.days_used is at 24");
_Static_assert(offsetof(advicebook_figures, screen_bytes) == 26, "advicebook_figures.screen_bytes is at 26");
_Static_assert(offsetof(advicebook_figures, element_bytes) == 28, "advicebook_figures.element_bytes is at 28");
_Static_assert(offsetof(advicebook_figures, sentence_bytes) == 30, "advicebook_figures.sentence_bytes is at 30");
_Static_assert(offsetof(advicebook_figures, kind) == 32, "advicebook_figures.kind is at 32");
_Static_assert(offsetof(advicebook_figures, uses_known) == 33, "advicebook_figures.uses_known is at 33");
_Static_assert(offsetof(advicebook_figures, people_known) == 34, "advicebook_figures.people_known is at 34");
_Static_assert(offsetof(advicebook_figures, spare_byte) == 35, "advicebook_figures.spare_byte is at 35");
_Static_assert(offsetof(advicebook_figures, project) == 36, "advicebook_figures.project is at 36");
_Static_assert(offsetof(advicebook_figures, version) == 40, "advicebook_figures.version is at 40");
_Static_assert(offsetof(advicebook_figures, spare_number) == 44, "advicebook_figures.spare_number is at 44");
_Static_assert(offsetof(advicebook_figures, cases) == 48, "advicebook_figures.cases is at 48");
_Static_assert(offsetof(advicebook_figures, cases_of) == 52, "advicebook_figures.cases_of is at 52");
_Static_assert(offsetof(advicebook_figures, spare_whole) == 56, "advicebook_figures.spare_whole is at 56");
_Static_assert(sizeof(advicebook_made) == ADVICEBOOK_MADE_BYTES, "advicebook_made is 80 bytes");
_Static_assert(offsetof(advicebook_made, digest) == 8, "advicebook_made.digest is at 8");
_Static_assert(offsetof(advicebook_made, figures) == 16, "advicebook_made.figures is at 16");
_Static_assert(sizeof(advicebook_answered) == ADVICEBOOK_ANSWERED_BYTES, "advicebook_answered is 32 bytes");
_Static_assert(offsetof(advicebook_answered, person) == 8, "advicebook_answered.person is at 8");
_Static_assert(offsetof(advicebook_answered, answer) == 12, "advicebook_answered.answer is at 12");
_Static_assert(offsetof(advicebook_answered, spare_byte) == 13, "advicebook_answered.spare_byte is at 13");
_Static_assert(offsetof(advicebook_answered, spare_code) == 14, "advicebook_answered.spare_code is at 14");
_Static_assert(offsetof(advicebook_answered, spare_first) == 16, "advicebook_answered.spare_first is at 16");
_Static_assert(offsetof(advicebook_answered, spare_second) == 24, "advicebook_answered.spare_second is at 24");
_Static_assert(sizeof(advicebook_gone) == ADVICEBOOK_GONE_BYTES, "advicebook_gone is 32 bytes");
_Static_assert(offsetof(advicebook_gone, why) == 8, "advicebook_gone.why is at 8");
_Static_assert(offsetof(advicebook_gone, spare_byte) == 9, "advicebook_gone.spare_byte is at 9");
_Static_assert(offsetof(advicebook_gone, spare_code) == 10, "advicebook_gone.spare_code is at 10");
_Static_assert(offsetof(advicebook_gone, spare_number) == 12, "advicebook_gone.spare_number is at 12");
_Static_assert(offsetof(advicebook_gone, spare_first) == 16, "advicebook_gone.spare_first is at 16");
_Static_assert(offsetof(advicebook_gone, spare_second) == 24, "advicebook_gone.spare_second is at 24");

extern const ev_entry advicebook_found_entry;
extern const ev_entry advicebook_made_entry;
extern const ev_entry advicebook_answered_entry;
extern const ev_entry advicebook_gone_entry;
extern const ev_catalog advicebook_library;

#endif
