#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_SOLD_RECIPES_SOLD_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_SOLD_RECIPES_SOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/recipes/trade_drain/trade_drain.h"

enum { RECIPES_SOLD_NIGHTS = 400, RECIPES_SOLD_PRODUCTS = 256, RECIPES_SOLD_BIND_NIGHT_SOLD = 0 };

typedef struct recipes_sold_night {
    int32_t night;
    uint16_t count;
    uint8_t final;
    uint8_t reserved;
    trade_drain_sold lines[RECIPES_SOLD_PRODUCTS];
} recipes_sold_night;

typedef struct recipes_sold_book {
    recipes_sold_night nights[RECIPES_SOLD_NIGHTS];
    uint32_t kept;
    uint32_t stale;
    uint32_t refused;
    int32_t latest;
} recipes_sold_book;

typedef struct recipes_sold_state {
    recipes_sold_book book;
} recipes_sold_state;

_Static_assert(sizeof(recipes_sold_night) == 2056, "a sold night is 2,056 bytes");
_Static_assert(sizeof(recipes_sold_book) == 822416, "the sold book is 822,416 bytes");
_Static_assert(RECIPES_SOLD_PRODUCTS == MIX_SOLD_MAX && RECIPES_SOLD_PRODUCTS == TRADE_DRAIN_SOLD_MAX, "one night's products");

extern const ev_module recipes_sold_module;

__attribute__((warn_unused_result)) uint32_t recipes_sold_slot(int32_t night);
__attribute__((warn_unused_result)) int32_t recipes_sold_oldest(const recipes_sold_book *book);
__attribute__((warn_unused_result)) const recipes_sold_night *recipes_sold_night_of(const recipes_sold_book *book, int32_t night);
__attribute__((warn_unused_result)) bool recipes_sold_full(const recipes_sold_night *night);

#endif
