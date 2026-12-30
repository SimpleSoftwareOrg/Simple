#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_ASK_SCREENS_ASK_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_ASK_SCREENS_ASK_H

#include "lib/mod/screenbook/catalog/screenbook_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"

enum { SCREENS_ASK_ARENA_BYTES = 524288, SCREENS_ASK_TEXT_BYTES = ROWS_TEXT_MAX - 8, SCREENS_ASK_WHY_BYTES = 4096 };

typedef struct screens_ask_scratch {
    _Alignas(16) unsigned char arena[SCREENS_ASK_ARENA_BYTES];
    char text[SCREENS_ASK_TEXT_BYTES];
    char why[SCREENS_ASK_WHY_BYTES];
    char document[SCREENBOOK_TEXT_BYTES + 8];
} screens_ask_scratch;

_Static_assert(sizeof(screens_ask_scratch) == 593920, "the ask scratch is 593,920 bytes");

extern const ev_module screens_ask_module;

#endif
