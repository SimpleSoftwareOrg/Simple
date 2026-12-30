#ifndef LIB_MOD_ADVICEBOOK_CATALOG_ADVICEBOOK_BOOK_H
#define LIB_MOD_ADVICEBOOK_CATALOG_ADVICEBOOK_BOOK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/advicebook/catalog/advicebook_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { ADVICEBOOK_OPEN_MOST = 64, ADVICEBOOK_KNOWN_MOST = 512, ADVICEBOOK_REST_DAYS = 90 };

enum { ADVICEBOOK_FREE = 0, ADVICEBOOK_OPEN = 4 };

typedef struct advicebook_entry {
    advicebook_made made;
    int64_t answered_us;
    uint32_t person;
    uint8_t state;
    uint8_t reserved[3];
    char text[ADVICEBOOK_TEXT_MOST];
} advicebook_entry;

typedef struct advicebook_book {
    uint32_t dropped;
    uint32_t refused;
    advicebook_entry entries[ADVICEBOOK_KNOWN_MOST];
} advicebook_book;

typedef enum advicebook_asking {
    ADVICEBOOK_IS_NEW = 0,
    ADVICEBOOK_IS_OPEN,
    ADVICEBOOK_IS_REQUESTED,
    ADVICEBOOK_IS_NEEDED,
    ADVICEBOOK_IS_RESTING,
    ADVICEBOOK_TOO_MANY_OPEN,
    ADVICEBOOK_BOOK_FULL,
    ADVICEBOOK_BAD_TEXT,
    ADVICEBOOK_BAD_FIGURES,
    ADVICEBOOK_PEOPLE_TOO_FEW
} advicebook_asking;

typedef enum advicebook_answer {
    ADVICEBOOK_TAKEN = 0,
    ADVICEBOOK_UNKNOWN_NUMBER,
    ADVICEBOOK_IS_CLOSED,
    ADVICEBOOK_WITHOUT_PERSON,
    ADVICEBOOK_WITHOUT_TIME,
    ADVICEBOOK_UNKNOWN_WORD
} advicebook_answer;

_Static_assert(sizeof(advicebook_entry) == 608, "an entry is 608 bytes");
_Static_assert(offsetof(advicebook_entry, text) == 96, "an entry has no hidden bytes");
_Static_assert(sizeof(advicebook_book) == 311304, "the book is 311,304 bytes");

__attribute__((warn_unused_result)) advicebook_asking advicebook_may_ask(const advicebook_book *book, const advicebook_found *event, ev_bytes tail,
                                                                         int64_t time_us);
__attribute__((warn_unused_result)) advicebook_answer advicebook_may_answer(const advicebook_book *book, const advicebook_answered *event, int64_t time_us);
__attribute__((warn_unused_result)) advicebook_answer advicebook_may_go(const advicebook_book *book, const advicebook_gone *event);
__attribute__((warn_unused_result)) const advicebook_entry *advicebook_request(const advicebook_book *book, const advicebook_answered *event, int64_t time_us);

__attribute__((warn_unused_result)) const advicebook_entry *advicebook_find(const advicebook_book *book, uint64_t number);
__attribute__((warn_unused_result)) uint32_t advicebook_list(const advicebook_book *book, uint8_t state, const advicebook_entry **list, uint32_t room);
__attribute__((warn_unused_result)) core_str_t advicebook_screen(const advicebook_entry *entry);
__attribute__((warn_unused_result)) core_str_t advicebook_element(const advicebook_entry *entry);
__attribute__((warn_unused_result)) core_str_t advicebook_sentence(const advicebook_entry *entry);

__attribute__((warn_unused_result)) advicebook_made advicebook_made_of(const advicebook_found *event, ev_bytes tail, uint64_t number);
void advicebook_book_on_found(advicebook_book *book, const ev_head *head, const advicebook_found *event, ev_bytes tail);
void advicebook_book_on_made(advicebook_book *book, const ev_head *head, const advicebook_made *event, ev_bytes tail);
void advicebook_book_on_answered(advicebook_book *book, const ev_head *head, const advicebook_answered *event);
void advicebook_book_on_gone(advicebook_book *book, const ev_head *head, const advicebook_gone *event);

#endif
