#ifndef LIB_MOD_CONSENTBOOK_CONSENTGIVEN_CONSENTGIVEN_H
#define LIB_MOD_CONSENTBOOK_CONSENTGIVEN_CONSENTGIVEN_H

#include "lib/mod/consentbook/catalog/consentbook_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct consentgiven_state {
    consentbook_settings settings;
} consentgiven_state;

extern const ev_module consentgiven_module;

#endif
