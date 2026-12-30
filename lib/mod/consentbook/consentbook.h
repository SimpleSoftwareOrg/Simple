#ifndef LIB_MOD_CONSENTBOOK_CONSENTBOOK_H
#define LIB_MOD_CONSENTBOOK_CONSENTBOOK_H

#include "lib/mod/consentbook/catalog/consentbook_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct consentbook_state {
    consentbook_book book;
} consentbook_state;

extern const ev_module consentbook_module;

#endif
