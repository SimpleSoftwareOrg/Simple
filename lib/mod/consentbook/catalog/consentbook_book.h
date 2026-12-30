#ifndef LIB_MOD_CONSENTBOOK_CATALOG_CONSENTBOOK_BOOK_H
#define LIB_MOD_CONSENTBOOK_CATALOG_CONSENTBOOK_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/slotindex/slotindex.h"
#include "lib/mod/consentbook/catalog/consentbook_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { CONSENTBOOK_PERSONS_MOST = 65536, CONSENTBOOK_CLASSES = 2, CONSENTBOOK_SORTS = 2, CONSENTBOOK_REASONS = 4 };

typedef struct consentbook_switch {
    uint32_t checked_day;
    uint8_t word;
    uint8_t spare[3];
    uint8_t reference[CONSENTBOOK_DIGEST_BYTES];
} consentbook_switch;

typedef struct consentbook_settings {
    uint32_t persons_most;
    uint32_t spare;
    uint8_t text[CONSENTBOOK_DIGEST_BYTES];
    consentbook_switch staff;
    consentbook_switch guest;
} consentbook_settings;

typedef struct consentbook_person {
    uint32_t number;
    uint8_t person_class;
    uint8_t spare[3];
} consentbook_person;

typedef struct consentbook_answer {
    int64_t time_us;
    uint8_t text[CONSENTBOOK_DIGEST_BYTES];
    uint8_t answer;
    char language[CONSENTBOOK_LANGUAGE_BYTES];
    uint8_t spare[5];
} consentbook_answer;

typedef struct consentbook_entry {
    consentbook_person person;
    consentbook_answer answers[CONSENTBOOK_SORTS];
} consentbook_entry;

typedef struct consentbook_book {
    uint32_t count;
    uint32_t ignored;
    uint32_t refused[CONSENTBOOK_REASONS];
    consentbook_switched switched[CONSENTBOOK_CLASSES];
    slotindex index;
    consentbook_entry entries[CONSENTBOOK_PERSONS_MOST];
} consentbook_book;

typedef struct consentbook_lists {
    core_str_t in_force;
    core_str_t answered[CONSENTBOOK_SORTS];
} consentbook_lists;

typedef struct consentbook_reading {
    const consentbook_settings *settings;
    const consentbook_book *book;
    consentbook_lists lists;
} consentbook_reading;

typedef struct consentbook_view {
    consentbook_answer answers[CONSENTBOOK_SORTS];
    uint8_t words[CONSENTBOOK_SORTS];
    uint8_t switch_word;
    uint8_t spare[5];
} consentbook_view;

_Static_assert((uint32_t)CONSENTBOOK_PERSONS_MOST == (uint32_t)SLOTINDEX_SLOTS, "the index has a slot for each person");
_Static_assert(sizeof(consentbook_settings) == 120, "the settings are 120 bytes");
_Static_assert(sizeof(consentbook_entry) == 104, "an entry is 104 bytes");
_Static_assert(sizeof(consentbook_book) == 7340216, "the book is 7,340,216 bytes");
_Static_assert(sizeof(consentbook_view) == 104, "a view is 104 bytes");

__attribute__((warn_unused_result)) consentbook_switched consentbook_switch_of(const consentbook_settings *settings, uint8_t person_class);
__attribute__((warn_unused_result)) uint8_t consentbook_word(const consentbook_reading *from, const consentbook_person *person, uint8_t sort);
void consentbook_look(const consentbook_reading *from, const consentbook_person *person, consentbook_view *view);

__attribute__((warn_unused_result)) bool consentbook_wanted_of(const consentbook_person *signed_in, const consentbook_wanted *content,
                                                               consentbook_wanted *event);
__attribute__((warn_unused_result)) consentbook_answered consentbook_answered_of(const consentbook_wanted *event);
__attribute__((warn_unused_result)) uint8_t consentbook_judge(const consentbook_settings *settings, const consentbook_book *book,
                                                              const consentbook_wanted *event);

void consentbook_book_on_answered(consentbook_book *book, const ev_head *head, const consentbook_answered *event);
void consentbook_book_on_refused(consentbook_book *book, const ev_head *head, const consentbook_refused *event);
void consentbook_book_on_switched(consentbook_book *book, const ev_head *head, const consentbook_switched *event);
void consentbook_book_on_forgotten(consentbook_book *book, const ev_head *head, const consentbook_forgotten *event);

#endif
