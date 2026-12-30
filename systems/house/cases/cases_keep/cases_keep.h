#ifndef SYSTEMS_HOUSE_CASES_CASES_KEEP_CASES_KEEP_H
#define SYSTEMS_HOUSE_CASES_CASES_KEEP_CASES_KEEP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/shared/house_access/house_access.h"

enum {
    CASES_KEEP_CASES = 1024,
    CASES_KEEP_GRANTS = 512,
    CASES_KEEP_CASE_GRANTS = 16,
    CASES_KEEP_POOL_BYTES = 262144,
    CASES_KEEP_ID_TRIES = 16
};

enum {
    CASES_KEEP_CASE_BYTES = 64,
    CASES_KEEP_GRANT_BYTES = 16,
    CASES_KEEP_BOOK_BYTES = 73752,
    CASES_KEEP_ENTRY_BYTES = 16,
    CASES_KEEP_TEXT_BYTES = 278544
};

typedef struct cases_keep_case {
    int64_t opened_us;
    int64_t changed_us;
    uint32_t case_id;
    uint32_t number;
    uint32_t opener;
    uint32_t editor;
    uint32_t assignee;
    int32_t night;
    uint8_t event[CASES_EVENT_BYTES];
    uint8_t status;
    uint8_t place;
    uint8_t reason;
    uint8_t erased;
    uint32_t reserved;
} cases_keep_case;

typedef struct cases_keep_grant {
    uint32_t case_id;
    uint32_t person;
    int32_t end_day;
    uint8_t level;
    uint8_t reserved[3];
} cases_keep_grant;

typedef struct cases_book {
    uint64_t seed;
    uint32_t count;
    uint32_t grant_count;
    uint32_t unapplied;
    uint32_t reserved;
    cases_keep_case cases[CASES_KEEP_CASES];
    cases_keep_grant grants[CASES_KEEP_GRANTS];
} cases_book;

typedef struct cases_text_entry {
    uint32_t case_id;
    uint32_t start;
    uint16_t title_bytes;
    uint16_t description_bytes;
    uint8_t erased;
    uint8_t reserved[3];
} cases_text_entry;

typedef struct cases_text {
    uint32_t count;
    uint32_t used;
    uint32_t dropped;
    uint32_t reserved;
    cases_text_entry entries[CASES_KEEP_CASES];
    char pool[CASES_KEEP_POOL_BYTES];
} cases_text;

typedef struct cases_keep_state {
    cases_book book;
    cases_text text;
} cases_keep_state;

typedef struct cases_keep_texts {
    core_str_t title;
    core_str_t description;
} cases_keep_texts;

_Static_assert(sizeof(cases_keep_case) == CASES_KEEP_CASE_BYTES, "a kept case is 64 bytes");
_Static_assert(offsetof(cases_keep_case, event) == 40, "cases_keep_case.event is at 40");
_Static_assert(sizeof(cases_keep_grant) == CASES_KEEP_GRANT_BYTES, "a kept grant is 16 bytes");
_Static_assert(sizeof(cases_book) == CASES_KEEP_BOOK_BYTES, "cases.book is 73,752 bytes");
_Static_assert(offsetof(cases_book, grants) == 65560, "cases_book.grants is at 65,560");
_Static_assert(sizeof(cases_text_entry) == CASES_KEEP_ENTRY_BYTES, "a text entry is 16 bytes");
_Static_assert(sizeof(cases_text) == CASES_KEEP_TEXT_BYTES, "cases.text is 278,544 bytes");

extern const ev_module cases_keep_module;

__attribute__((warn_unused_result)) bool cases_keep_accepts(const cases_case_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) uint32_t cases_keep_count(const cases_book *book);
__attribute__((warn_unused_result)) uint32_t cases_keep_grant_count(const cases_book *book);
__attribute__((warn_unused_result)) const cases_keep_case *cases_keep_find(const cases_book *book, uint32_t case_id);
__attribute__((warn_unused_result)) const cases_keep_grant *cases_keep_grant_of(const cases_book *book, uint32_t case_id, uint32_t person);
__attribute__((warn_unused_result)) uint32_t cases_keep_case_grants(const cases_book *book, uint32_t case_id);
__attribute__((warn_unused_result)) bool cases_keep_text_of(const cases_text *text, const cases_keep_case *found, cases_keep_texts *texts);
__attribute__((warn_unused_result)) uint32_t cases_keep_room(const cases_text *text, uint32_t case_id);
__attribute__((warn_unused_result)) uint32_t cases_keep_new_id(const cases_book *book, uint64_t salt);
__attribute__((warn_unused_result)) uint32_t cases_keep_next_number(const cases_book *book, uint32_t year);
__attribute__((warn_unused_result)) uint64_t cases_keep_mix(uint64_t value);
void cases_keep_facts(const cases_book *book, uint32_t case_id, house_case_facts *facts);

#endif
