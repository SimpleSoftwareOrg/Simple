#ifndef LIB_MOD_SCREENBOOK_SCREENBOOK_H
#define LIB_MOD_SCREENBOOK_SCREENBOOK_H

#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct screenbook_state {
    screenbook_book book;
} screenbook_state;

extern const ev_module screenbook_module;

#endif
