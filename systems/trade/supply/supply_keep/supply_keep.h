#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_SUPPLY_KEEP_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_SUPPLY_KEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/supply/catalog/supply_catalog.h"

enum { SUPPLY_KEEP_SUPPLIERS = 4, SUPPLY_KEEP_ARTICLES = 512, SUPPLY_KEEP_PRICES = 128 };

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
    uint16_t prices_left;
    int32_t left_from;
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
_Static_assert(sizeof(supply_article) == 1624, "an article is 1,624 bytes");
_Static_assert(sizeof(supply_supplier) == 831556, "a supplier is 831,556 bytes");
_Static_assert(sizeof(supply_book) == 3326240, "the supply book is 3,326,240 bytes");

extern const ev_module supply_keep_module;

__attribute__((warn_unused_result)) const supply_supplier *supply_book_supplier(const supply_book *book, const char eik[SUPPLY_EIK_BYTES]);
__attribute__((warn_unused_result)) const supply_article *supply_book_article(const supply_supplier *supplier, const char code[SUPPLY_CODE_BYTES]);
__attribute__((warn_unused_result)) const supply_price *supply_book_price_on(const supply_article *article, int32_t day);
__attribute__((warn_unused_result)) bool supply_book_price_left(const supply_article *article, int32_t day);

#endif
