#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_ASK_RECIPES_ASK_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_ASK_RECIPES_ASK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"

enum { RECIPES_ASK_ARENA_BYTES = 262144, RECIPES_ASK_TEXT_BYTES = 4096 };

enum { RECIPES_ASK_PAGE_BYTES = 24576, RECIPES_ASK_AMOUNT_MAX = 10000, RECIPES_ASK_SIZE_MAX = 100000 };

enum { RECIPES_ASK_SHAPE_LINE = 1, RECIPES_ASK_KEY_TEXT = 1, RECIPES_ASK_KEY_NUMBER = 2 };

typedef struct recipes_ask_scratch {
    _Alignas(16) unsigned char arena[RECIPES_ASK_ARENA_BYTES];
    char text[RECIPES_ASK_TEXT_BYTES];
} recipes_ask_scratch;

_Static_assert(sizeof(recipes_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(RECIPES_ASK_AMOUNT_MAX * 1000 == RECIPES_AMOUNT_MILLI_MAX, "the amount limit is the catalog's");
_Static_assert(RECIPES_ASK_SIZE_MAX * 1000 == RECIPES_SIZE_MILLI_MAX, "the size limit is the catalog's");

extern const ev_module recipes_ask_module;

#endif
