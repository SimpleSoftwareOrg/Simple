#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_DRAINED_RECIPES_DRAINED_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_DRAINED_RECIPES_DRAINED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"
#include "systems/trade/recipes/trade_drain/trade_drain.h"

enum {
    RECIPES_DRAINED_NIGHTS = RECIPES_SOLD_NIGHTS,
    RECIPES_DRAINED_CHANGES = 64,
    RECIPES_DRAINED_KEYS = RECIPES_KEEP_RECIPES + RECIPES_DRAINED_CHANGES,
    RECIPES_DRAINED_QUIET_S = 60,
    RECIPES_DRAINED_RETRY_S = 60,
    RECIPES_DRAINED_PER_WAKE = 4,
    RECIPES_DRAINED_BIND_NIGHT_SOLD = 0,
    RECIPES_DRAINED_BIND_ARTICLE = 1
};

enum { RECIPES_CHANGED_PRODUCT = 1, RECIPES_CHANGED_STOCK = 2, RECIPES_CHANGED_ARTICLE = 3 };

typedef struct recipes_drained_night {
    int32_t night;
    uint8_t pending;
    uint8_t sent;
    uint8_t reserved[2];
    uint32_t sent_gen;
    uint32_t reserved_gen;
    int64_t gross_cents;
} recipes_drained_night;

typedef struct recipes_drained_change {
    uint32_t key;
    uint32_t gen;
    uint8_t what;
    uint8_t reserved[3];
} recipes_drained_change;

typedef struct recipes_drained_book {
    recipes_drained_night nights[RECIPES_DRAINED_NIGHTS];
    recipes_drained_change changes[RECIPES_DRAINED_CHANGES];
    int64_t changed_s;
    uint32_t gen;
    uint32_t settled_gen;
    uint32_t wake_s;
    uint32_t sent;
    uint32_t resent;
    uint32_t refused;
} recipes_drained_book;

typedef struct recipes_drained_state {
    recipes_drained_book book;
} recipes_drained_state;

typedef struct recipes_drained_keys {
    uint32_t products[RECIPES_DRAINED_KEYS];
    uint32_t gens[RECIPES_DRAINED_KEYS];
    uint32_t count;
    uint32_t everything;
} recipes_drained_keys;

typedef struct recipes_drained_scratch {
    recipes_drained_book after;
    recipes_drained_keys keys;
    trade_drain_output drained;
    recipes_tables tables;
} recipes_drained_scratch;

typedef struct recipes_drained_books {
    const recipes_book *recipes;
    const recipes_sold_book *sold;
} recipes_drained_books;

_Static_assert(sizeof(recipes_drained_night) == 24, "a drained night is 24 bytes");
_Static_assert(sizeof(recipes_drained_change) == 12, "a change is 12 bytes");
_Static_assert(sizeof(recipes_drained_book) == 10400, "the drained book is 10,400 bytes");

extern const ev_module recipes_drained_module;
extern const clockwake_probe recipes_drained_clock_probe;

__attribute__((warn_unused_result)) uint32_t recipes_drained_slot(int32_t night);
__attribute__((warn_unused_result)) const recipes_drained_night *recipes_drained_night_of(const recipes_drained_book *book, int32_t night);
void recipes_drained_keys_build(const recipes_drained_book *book, const recipes_book *recipes, recipes_drained_keys *keys);
__attribute__((warn_unused_result)) bool recipes_drained_stale(const recipes_drained_book *book, const recipes_drained_keys *keys,
                                                               const recipes_sold_night *sold, const recipes_drained_night *slot);
__attribute__((warn_unused_result)) clockwake_need recipes_drained_need(const recipes_drained_book *book, const recipes_drained_books *books, int64_t time_us,
                                                                        recipes_drained_keys *keys);

#endif
