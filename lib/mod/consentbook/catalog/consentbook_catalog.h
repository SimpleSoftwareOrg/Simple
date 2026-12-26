#ifndef LIB_MOD_CONSENTBOOK_CATALOG_CONSENTBOOK_CATALOG_H
#define LIB_MOD_CONSENTBOOK_CATALOG_CONSENTBOOK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CONSENTBOOK_WANTED_BYTES = 48,
    CONSENTBOOK_ANSWERED_BYTES = 48,
    CONSENTBOOK_REFUSED_BYTES = 16,
    CONSENTBOOK_SWITCHED_BYTES = 80,
    CONSENTBOOK_FORGOTTEN_BYTES = 16,
    CONSENTBOOK_DIGEST_BYTES = 32,
    CONSENTBOOK_LANGUAGE_BYTES = 2,
    CONSENTBOOK_DAY_LAST = 2932896
};

enum { CONSENTBOOK_OFF = 0, CONSENTBOOK_ASK = 1, CONSENTBOOK_ON = 2 };

enum { CONSENTBOOK_STAFF = 1, CONSENTBOOK_GUEST = 2 };

enum { CONSENTBOOK_USE = 1, CONSENTBOOK_TAPS = 2, CONSENTBOOK_USE_AND_TAPS = 3 };

enum { CONSENTBOOK_YES = 1, CONSENTBOOK_NO = 2 };

enum {
    CONSENTBOOK_TAKEN = 0,
    CONSENTBOOK_SWITCH_OFF = 1,
    CONSENTBOOK_UNKNOWN_PERSON = 2,
    CONSENTBOOK_TEXT_NOT_IN_FORCE = 3,
    CONSENTBOOK_FULL = 4
};

typedef struct consentbook_wanted {
    uint32_t person;
    uint8_t person_class;
    uint8_t sorts;
    uint8_t answer;
    uint8_t spare_byte;
    uint8_t text[CONSENTBOOK_DIGEST_BYTES];
    char language[CONSENTBOOK_LANGUAGE_BYTES];
    uint16_t spare_code;
    uint32_t spare_number;
} consentbook_wanted;

typedef struct consentbook_answered {
    uint32_t person;
    uint8_t person_class;
    uint8_t sorts;
    uint8_t answer;
    uint8_t spare_byte;
    uint8_t text[CONSENTBOOK_DIGEST_BYTES];
    char language[CONSENTBOOK_LANGUAGE_BYTES];
    uint16_t spare_code;
    uint32_t spare_number;
} consentbook_answered;

typedef struct consentbook_refused {
    uint8_t why;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint32_t spare_number;
    uint64_t spare_whole;
} consentbook_refused;

typedef struct consentbook_switched {
    uint32_t checked_day;
    uint8_t person_class;
    uint8_t word;
    uint16_t spare_code;
    uint8_t reference[CONSENTBOOK_DIGEST_BYTES];
    uint8_t text[CONSENTBOOK_DIGEST_BYTES];
    uint64_t spare_whole;
} consentbook_switched;

typedef struct consentbook_forgotten {
    uint32_t person;
    uint8_t person_class;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint64_t spare_whole;
} consentbook_forgotten;

_Static_assert(sizeof(consentbook_wanted) == CONSENTBOOK_WANTED_BYTES, "consentbook_wanted is 48 bytes");
_Static_assert(offsetof(consentbook_wanted, person_class) == 4, "consentbook_wanted.person_class is at 4");
_Static_assert(offsetof(consentbook_wanted, sorts) == 5, "consentbook_wanted.sorts is at 5");
_Static_assert(offsetof(consentbook_wanted, answer) == 6, "consentbook_wanted.answer is at 6");
_Static_assert(offsetof(consentbook_wanted, spare_byte) == 7, "consentbook_wanted.spare_byte is at 7");
_Static_assert(offsetof(consentbook_wanted, text) == 8, "consentbook_wanted.text is at 8");
_Static_assert(offsetof(consentbook_wanted, language) == 40, "consentbook_wanted.language is at 40");
_Static_assert(offsetof(consentbook_wanted, spare_code) == 42, "consentbook_wanted.spare_code is at 42");
_Static_assert(offsetof(consentbook_wanted, spare_number) == 44, "consentbook_wanted.spare_number is at 44");
_Static_assert(sizeof(consentbook_answered) == CONSENTBOOK_ANSWERED_BYTES, "consentbook_answered is 48 bytes");
_Static_assert(offsetof(consentbook_answered, person_class) == 4, "consentbook_answered.person_class is at 4");
_Static_assert(offsetof(consentbook_answered, sorts) == 5, "consentbook_answered.sorts is at 5");
_Static_assert(offsetof(consentbook_answered, answer) == 6, "consentbook_answered.answer is at 6");
_Static_assert(offsetof(consentbook_answered, spare_byte) == 7, "consentbook_answered.spare_byte is at 7");
_Static_assert(offsetof(consentbook_answered, text) == 8, "consentbook_answered.text is at 8");
_Static_assert(offsetof(consentbook_answered, language) == 40, "consentbook_answered.language is at 40");
_Static_assert(offsetof(consentbook_answered, spare_code) == 42, "consentbook_answered.spare_code is at 42");
_Static_assert(offsetof(consentbook_answered, spare_number) == 44, "consentbook_answered.spare_number is at 44");
_Static_assert(sizeof(consentbook_refused) == CONSENTBOOK_REFUSED_BYTES, "consentbook_refused is 16 bytes");
_Static_assert(offsetof(consentbook_refused, spare_byte) == 1, "consentbook_refused.spare_byte is at 1");
_Static_assert(offsetof(consentbook_refused, spare_code) == 2, "consentbook_refused.spare_code is at 2");
_Static_assert(offsetof(consentbook_refused, spare_number) == 4, "consentbook_refused.spare_number is at 4");
_Static_assert(offsetof(consentbook_refused, spare_whole) == 8, "consentbook_refused.spare_whole is at 8");
_Static_assert(sizeof(consentbook_switched) == CONSENTBOOK_SWITCHED_BYTES, "consentbook_switched is 80 bytes");
_Static_assert(offsetof(consentbook_switched, person_class) == 4, "consentbook_switched.person_class is at 4");
_Static_assert(offsetof(consentbook_switched, word) == 5, "consentbook_switched.word is at 5");
_Static_assert(offsetof(consentbook_switched, spare_code) == 6, "consentbook_switched.spare_code is at 6");
_Static_assert(offsetof(consentbook_switched, reference) == 8, "consentbook_switched.reference is at 8");
_Static_assert(offsetof(consentbook_switched, text) == 40, "consentbook_switched.text is at 40");
_Static_assert(offsetof(consentbook_switched, spare_whole) == 72, "consentbook_switched.spare_whole is at 72");
_Static_assert(sizeof(consentbook_forgotten) == CONSENTBOOK_FORGOTTEN_BYTES, "consentbook_forgotten is 16 bytes");
_Static_assert(offsetof(consentbook_forgotten, person_class) == 4, "consentbook_forgotten.person_class is at 4");
_Static_assert(offsetof(consentbook_forgotten, spare_byte) == 5, "consentbook_forgotten.spare_byte is at 5");
_Static_assert(offsetof(consentbook_forgotten, spare_code) == 6, "consentbook_forgotten.spare_code is at 6");
_Static_assert(offsetof(consentbook_forgotten, spare_whole) == 8, "consentbook_forgotten.spare_whole is at 8");

extern const ev_entry consentbook_wanted_entry;
extern const ev_entry consentbook_answered_entry;
extern const ev_entry consentbook_refused_entry;
extern const ev_entry consentbook_switched_entry;
extern const ev_entry consentbook_forgotten_entry;
extern const ev_catalog consentbook_library;

#endif
