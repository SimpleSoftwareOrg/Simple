#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_GOODS_SUPPLY_GOODS_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_GOODS_SUPPLY_GOODS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/supply/supply_keep/supply_keep.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"

enum { SUPPLY_GOODS_NIGHTS_MAX = 62, SUPPLY_GOODS_ITEMS = 256, SUPPLY_GOODS_NO_UNIT = 0 };

enum {
    SUPPLY_GOODS_PRICED = 1,
    SUPPLY_GOODS_NO_ARTICLE = 2,
    SUPPLY_GOODS_NO_PRICE = 4,
    SUPPLY_GOODS_TOO_LARGE = 8
};

typedef struct supply_goods_cost {
    int64_t net_cents;
    int64_t gross_cents;
    uint8_t flags;
    uint8_t supplier;
    uint16_t article;
    uint8_t reserved[4];
} supply_goods_cost;

typedef struct supply_goods_books {
    const supply_book *supply;
    const supply_nights_book *nights;
} supply_goods_books;

typedef struct supply_goods_nights {
    int32_t first;
    int32_t last;
} supply_goods_nights;

typedef struct supply_goods_item {
    uint32_t stock;
    uint8_t flags;
    uint8_t reserved[3];
} supply_goods_item;

typedef struct supply_goods_scratch {
    supply_goods_item items[SUPPLY_GOODS_ITEMS];
    uint32_t item_count;
    uint32_t broken;
} supply_goods_scratch;

typedef struct supply_goods_total {
    int64_t net_cents;
    uint64_t held_nights;
    uint64_t incomplete_nights;
    uint64_t older_nights;
    uint32_t uncosted_items;
    uint32_t no_article_items;
    uint32_t no_price_items;
    uint32_t too_large_items;
    uint32_t uncosted_lines;
    uint8_t known;
    uint8_t reserved[3];
} supply_goods_total;

_Static_assert(sizeof(supply_goods_scratch) == 2056, "a goods scratch is 2,056 bytes");
_Static_assert(sizeof(supply_goods_total) == 56, "a goods total is 56 bytes");

bool supply_goods_add(int64_t *sum, int64_t value);
bool supply_goods_mul_div(int64_t value, int64_t times, int64_t over, int64_t *result);
supply_goods_cost supply_goods_price(const supply_book *book, const recipes_drained_stock *line, int32_t night);
bool supply_goods_older(const supply_nights_book *book, int32_t night);
bool supply_goods_incomplete(const supply_night *kept);
void supply_goods_night(const supply_goods_books *books, int32_t night, supply_goods_scratch *scratch, supply_goods_total *total);
bool supply_goods_span(const supply_goods_books *books, supply_goods_nights span, supply_goods_scratch *scratch,
                       supply_goods_total *total);

#endif
