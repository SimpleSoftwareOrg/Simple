#ifndef LIB_MOD_NOTICE_CATALOG_NOTICE_BOOK_H
#define LIB_MOD_NOTICE_CATALOG_NOTICE_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { NOTICE_BOOK_ROWS = 1024, NOTICE_BOOK_NONE = NOTICE_BOOK_ROWS, NOTICE_BOOK_PUT_OFF_MOST = 8 };

typedef struct notice_put_off {
    uint32_t person;
    uint32_t until_s;
} notice_put_off;

typedef struct notice_row {
    notice_kept kept;
    uint64_t to_whom;
    uint32_t changed_s;
    uint32_t step_since_s;
    uint32_t step_until_s;
    uint32_t closed_s;
    uint32_t by_person;
    uint16_t answered_change;
    uint8_t how;
    uint8_t choice;
    uint8_t way;
    uint8_t reserved[7];
    notice_put_off put_off[NOTICE_BOOK_PUT_OFF_MOST];
} notice_row;

typedef struct notice_book {
    uint64_t last_number;
    notice_row rows[NOTICE_BOOK_ROWS];
    unsigned char texts[NOTICE_BOOK_ROWS][NOTICE_TAIL_MOST];
} notice_book;

typedef struct notice_texts {
    ev_bytes title;
    ev_bytes words;
    ev_bytes choices[NOTICE_CHOICES_MOST];
} notice_texts;

_Static_assert(sizeof(notice_row) == 200, "a row of the book is 200 bytes");
_Static_assert(sizeof(notice_book) == 1335304, "the book is 1,335,304 bytes");

__attribute__((warn_unused_result)) bool notice_book_next(const notice_book *book, uint32_t *place);
__attribute__((warn_unused_result)) uint32_t notice_book_by_number(const notice_book *book, uint64_t number);
__attribute__((warn_unused_result)) uint32_t notice_book_by_cause(const notice_book *book, uint16_t kind, const uint8_t subject[NOTICE_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) bool notice_book_texts(const notice_book *book, uint32_t place, notice_texts *texts);
__attribute__((warn_unused_result)) bool notice_texts_read(const notice_raise *raise, ev_bytes tail, notice_texts *texts);

#endif
