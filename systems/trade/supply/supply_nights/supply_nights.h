#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_NIGHTS_SUPPLY_NIGHTS_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_NIGHTS_SUPPLY_NIGHTS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"

enum { SUPPLY_NIGHTS = 256, SUPPLY_NIGHT_LINES = 128, SUPPLY_NIGHTS_BIND_DRAINED = 0, SUPPLY_NIGHT_CAPPED = 2 };

typedef struct supply_night {
    int32_t night;
    uint16_t count;
    uint8_t flags;
    uint8_t reserved;
    int64_t gross_cents;
    int64_t entries_milli;
    recipes_drained_stock lines[SUPPLY_NIGHT_LINES];
} supply_night;

typedef struct supply_nights_book {
    supply_night nights[SUPPLY_NIGHTS];
    uint32_t count;
    uint32_t kept;
    uint32_t stale;
    uint32_t refused;
} supply_nights_book;

typedef struct supply_nights_state {
    supply_nights_book book;
} supply_nights_state;

_Static_assert(sizeof(supply_night) == 2072, "a kept night is 2,072 bytes");
_Static_assert(sizeof(supply_nights_book) == 530448, "the nights book is 530,448 bytes");

extern const ev_module supply_nights_module;

__attribute__((warn_unused_result)) const supply_night *supply_nights_find(const supply_nights_book *book, int32_t night);
__attribute__((warn_unused_result)) int32_t supply_nights_oldest(const supply_nights_book *book);

#endif
