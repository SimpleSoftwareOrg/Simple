#ifndef LIB_MOD_SWITCHES_SWITCHES_H
#define LIB_MOD_SWITCHES_SWITCHES_H

#include "lib/mod/switches/catalog/switches_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct switches_state {
    switches_table table;
    switches_book book;
} switches_state;

_Static_assert(offsetof(switches_state, book) == sizeof(switches_table), "the book follows the table");

extern const ev_module switches_module;

#endif
