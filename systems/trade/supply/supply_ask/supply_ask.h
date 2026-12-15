#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_ASK_SUPPLY_ASK_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_ASK_SUPPLY_ASK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/supply/catalog/supply_catalog.h"

enum { SUPPLY_ASK_ARENA_BYTES = 229376, SUPPLY_ASK_TEXT_BYTES = 4096, SUPPLY_ASK_PAGE_BYTES = 24576 };

enum { SUPPLY_ASK_SHAPE_LINE = 1, SUPPLY_ASK_KEY_TEXT = 1, SUPPLY_ASK_KEY_NUMBER = 2 };

enum { SUPPLY_ASK_PACK_MAX = 100000, SUPPLY_ASK_PRICE_MAX = 1000000 };

typedef struct supply_ask_scratch {
    _Alignas(16) unsigned char arena[SUPPLY_ASK_ARENA_BYTES];
    char text[SUPPLY_ASK_TEXT_BYTES];
    supply_price_row rows[SUPPLY_ROWS_MAX];
} supply_ask_scratch;

_Static_assert(sizeof(supply_ask_scratch) == 235520, "the ask scratch is 235,520 bytes");
_Static_assert(SUPPLY_ASK_PACK_MAX * 1000 == SUPPLY_PACK_MILLI_MAX, "the pack limit is the catalog's");
_Static_assert(SUPPLY_ASK_PRICE_MAX * 100 == SUPPLY_PRICE_CENTS_MAX, "the price limit is the catalog's");

extern const ev_module supply_ask_module;

#endif
