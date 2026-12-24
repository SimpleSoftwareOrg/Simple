#ifndef LIB_MOD_ADVICEBOOK_ADVICEBOOK_H
#define LIB_MOD_ADVICEBOOK_ADVICEBOOK_H

#include "lib/mod/advicebook/catalog/advicebook_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct advicebook_state {
    advicebook_book book;
} advicebook_state;

extern const ev_module advicebook_module;

#endif
