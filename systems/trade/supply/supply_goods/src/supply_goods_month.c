#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/supply/supply_goods/supply_goods.h"

bool supply_goods_older(const supply_nights_book *book, int32_t night) {
    return supply_nights_find(book, night) == NULL && book->count >= SUPPLY_NIGHTS && night < supply_nights_oldest(book);
}

bool supply_goods_incomplete(const supply_night *kept) {
    return kept->flags != 0u;
}

typedef struct goods_run {
    const supply_goods_books *books;
    supply_goods_scratch *scratch;
    supply_goods_total *total;
} goods_run;

static supply_goods_item *item_for(supply_goods_scratch *scratch, uint32_t stock) {
    uint32_t place = 0;
    while (place < scratch->item_count && scratch->items[place].stock != stock) place++;
    if (place < scratch->item_count) return &scratch->items[place];
    if (place >= SUPPLY_GOODS_ITEMS) return NULL;
    scratch->items[place] = (supply_goods_item){.stock = stock};
    scratch->item_count++;
    return &scratch->items[place];
}

static void count_reason(uint32_t *items, const supply_goods_item *item, uint8_t flags, uint8_t reason) {
    if ((flags & reason) != 0u && (item->flags & reason) == 0u) (*items)++;
}

static void take_uncosted(supply_goods_scratch *scratch, supply_goods_total *total, uint32_t stock, uint8_t flags) {
    supply_goods_item *item = item_for(scratch, stock);
    total->uncosted_lines++;
    if (item == NULL) {
        scratch->broken = 1;
        return;
    }
    if (item->flags == 0u) total->uncosted_items++;
    count_reason(&total->no_article_items, item, flags, SUPPLY_GOODS_NO_ARTICLE);
    count_reason(&total->no_price_items, item, flags, SUPPLY_GOODS_NO_PRICE);
    count_reason(&total->too_large_items, item, flags, SUPPLY_GOODS_TOO_LARGE);
    item->flags |= flags;
}

static void add_night(const goods_run *run, int32_t night, uint32_t place) {
    const supply_goods_books *books = run->books;
    supply_goods_scratch *scratch = run->scratch;
    supply_goods_total *total = run->total;
    const supply_night *kept = supply_nights_find(books->nights, night);
    uint64_t bit = UINT64_C(1) << (place % 64u);
    if (kept == NULL) {
        if (supply_goods_older(books->nights, night)) total->older_nights |= bit;
        return;
    }
    total->held_nights |= bit;
    if (supply_goods_incomplete(kept)) total->incomplete_nights |= bit;
    for (uint32_t index = 0; index < kept->count && index < SUPPLY_NIGHT_LINES; index++) {
        supply_goods_cost cost = supply_goods_price(books->supply, &kept->lines[index], night);
        if (cost.flags != SUPPLY_GOODS_PRICED) {
            take_uncosted(scratch, total, kept->lines[index].stock, cost.flags);
        } else if (!supply_goods_add(&total->net_cents, cost.net_cents)) {
            scratch->broken = 1;
        }
    }
}

static void start(supply_goods_scratch *scratch, supply_goods_total *total) {
    memset(scratch, 0, sizeof *scratch);
    memset(total, 0, sizeof *total);
}

static void finish(const supply_goods_scratch *scratch, supply_goods_total *total) {
    total->known = scratch->broken == 0u;
    if (total->known) return;
    total->net_cents = 0;
    total->uncosted_items = 0;
    total->no_article_items = 0;
    total->no_price_items = 0;
    total->too_large_items = 0;
    total->uncosted_lines = 0;
}

void supply_goods_night(const supply_goods_books *books, int32_t night, supply_goods_scratch *scratch, supply_goods_total *total) {
    goods_run run = {.books = books, .scratch = scratch, .total = total};
    start(scratch, total);
    add_night(&run, night, 0);
    finish(scratch, total);
}

bool supply_goods_span(const supply_goods_books *books, supply_goods_nights span, supply_goods_scratch *scratch,
                       supply_goods_total *total) {
    goods_run run = {.books = books, .scratch = scratch, .total = total};
    int64_t nights = (int64_t)span.last - span.first + 1;
    start(scratch, total);
    if (nights < 1 || nights > SUPPLY_GOODS_NIGHTS_MAX) return false;
    for (uint32_t place = 0; place < (uint32_t)nights; place++) {
        add_night(&run, (int32_t)((int64_t)span.first + place), place);
    }
    finish(scratch, total);
    return true;
}
