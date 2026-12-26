#ifndef LIB_MOD_ADVICEBOOK_CATALOG_SRC_ADVICEBOOK_INNER_H
#define LIB_MOD_ADVICEBOOK_CATALOG_SRC_ADVICEBOOK_INNER_H

#include <stdint.h>

#include "lib/mod/advicebook/catalog/advicebook_book.h"

typedef struct advicebook_question {
    uint64_t digest;
    int64_t time_us;
} advicebook_question;

advicebook_asking advicebook_judge(const advicebook_book *book, const advicebook_question *question);
advicebook_asking advicebook_check(const advicebook_figures *figures, ev_bytes tail);
uint64_t advicebook_digest(const advicebook_figures *figures, ev_bytes tail);
uint32_t advicebook_place(const advicebook_book *book, const advicebook_question *question);

#endif
