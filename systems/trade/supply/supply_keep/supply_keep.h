#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_SUPPLY_KEEP_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_SUPPLY_KEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/supply/catalog/supply_catalog.h"

enum { SUPPLY_KEEP_SUPPLIERS = 4, SUPPLY_KEEP_ARTICLES = 512, SUPPLY_KEEP_PRICES = 8 };

typedef struct supply_price {
    int32_t effective;
    int32_t net_pack_cents;
    uint16_t vat_permille;
    uint8_t source;
    uint8_t reserved;
} supply_price;

typedef struct supply_article {
    char code[SUPPLY_CODE_BYTES];
    char name[SUPPLY_NAME_BYTES];
    int32_t pack_milli;
    uint32_t stock;
    uint8_t unit;
    uint8_t price_count;
    uint8_t reserved[2];
    supply_price prices[SUPPLY_KEEP_PRICES];
} supply_article;

typedef struct supply_supplier {
    char eik[SUPPLY_EIK_BYTES];
    char name[SUPPLY_NAME_BYTES];
    uint8_t reserved[3];
    uint32_t article_count;
    supply_article articles[SUPPLY_KEEP_ARTICLES];
} supply_supplier;

typedef struct supply_book {
    supply_supplier suppliers[SUPPLY_KEEP_SUPPLIERS];
    uint32_t supplier_count;
    uint32_t observed;
    uint32_t unmatched;
    uint32_t refused;
} supply_book;

typedef struct supply_keep_state {
    supply_book book;
} supply_keep_state;

_Static_assert(sizeof(supply_price) == 12, "a price is 12 bytes");
_Static_assert(sizeof(supply_article) == 180, "an article is 180 bytes");
_Static_assert(sizeof(supply_supplier) == 92228, "a supplier is 92,228 bytes");
_Static_assert(sizeof(supply_book) == 368928, "the supply book is 368,928 bytes");

extern const ev_module supply_keep_module;

__attribute__((warn_unused_result)) const supply_supplier *supply_book_supplier(const supply_book *book, const char eik[SUPPLY_EIK_BYTES]);
__attribute__((warn_unused_result)) const supply_article *supply_book_article(const supply_supplier *supplier, const char code[SUPPLY_CODE_BYTES]);
__attribute__((warn_unused_result)) const supply_price *supply_book_price_on(const supply_article *article, int32_t day);

#endif
