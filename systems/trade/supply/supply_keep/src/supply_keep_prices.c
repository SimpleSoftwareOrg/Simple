#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/trade/supply/supply_keep/src/supply_keep_part.h"

enum { ROW_BYTES = sizeof(supply_price_row) };

static uint32_t kept_prices(const supply_article *article) {
    return article->price_count < SUPPLY_KEEP_PRICES ? article->price_count : SUPPLY_KEEP_PRICES;
}

static uint32_t place_of(const supply_article *article, const supply_price *price, bool *same) {
    uint32_t count = kept_prices(article);
    uint32_t place = 0;
    while (place < count && article->prices[place].effective > price->effective) place++;
    *same = place < count && article->prices[place].effective == price->effective && article->prices[place].source == price->source;
    return place;
}

static void count_left(supply_article *article, int32_t day) {
    if (article->prices_left == 0u || day < article->left_from) article->left_from = day;
    if (article->prices_left < UINT16_MAX) article->prices_left++;
}

static int32_t leaving_day(const supply_article *article, const supply_price *price) {
    int32_t oldest = article->prices[SUPPLY_KEEP_PRICES - 1u].effective;
    return price->effective < oldest ? price->effective : oldest;
}

void supply_keep_add_price(supply_book *book, supply_article *article, const supply_price *price) {
    bool same = false;
    uint32_t place = place_of(article, price, &same);
    uint32_t count = kept_prices(article);
    supply_keep_count(&book->observed);
    if (!same && count == SUPPLY_KEEP_PRICES) count_left(article, leaving_day(article, price));
    if (place >= SUPPLY_KEEP_PRICES) return;
    if (!same) {
        uint32_t moved = (count < SUPPLY_KEEP_PRICES ? count : SUPPLY_KEEP_PRICES - 1u) - place;
        memmove(&article->prices[place + 1u], &article->prices[place], (size_t)moved * sizeof article->prices[0]);
        article->price_count = core_at_most_u8(count + 1u, SUPPLY_KEEP_PRICES);
    }
    article->prices[place] = *price;
}

const supply_price *supply_book_price_on(const supply_article *article, int32_t day) {
    uint32_t count = article == NULL ? 0u : kept_prices(article);
    for (uint32_t index = 0; index < count; index++) {
        if (article->prices[index].effective <= day) return &article->prices[index];
    }
    return NULL;
}

bool supply_book_price_left(const supply_article *article, int32_t day) {
    if (article == NULL || article->prices_left == 0u || day < article->left_from) return false;
    return supply_book_price_on(article, day) == NULL;
}

static bool prices_hold(const supply_prices_set *event, ev_bytes tail) {
    if (event->count > SUPPLY_ROWS_MAX || tail.len != (uint32_t)event->count * ROW_BYTES) return false;
    if (event->source < SUPPLY_SOURCE_LIST || event->source > SUPPLY_SOURCE_INVOICE) return false;
    return event->effective >= SUPPLY_DAY_MIN && event->effective <= SUPPLY_DAY_MAX;
}

static bool row_holds(const supply_price_row *row) {
    return row->net_pack_cents >= 0 && row->net_pack_cents <= SUPPLY_PRICE_CENTS_MAX && row->vat_permille <= SUPPLY_VAT_PERMILLE_MAX;
}

static void add_row(supply_book *book, supply_supplier *supplier, const supply_prices_set *event, const supply_price_row *row) {
    supply_article *article = row_holds(row) ? supply_keep_article(supplier, row->code) : NULL;
    supply_price price = {.effective = event->effective, .net_pack_cents = row->net_pack_cents,
                          .vat_permille = row->vat_permille, .source = event->source};
    if (article == NULL) {
        supply_keep_count(&book->unmatched);
        return;
    }
    supply_keep_add_price(book, article, &price);
}

void supply_keep_book_on_prices_set(supply_book *book, const ev_head *head, const supply_prices_set *event, ev_bytes tail) {
    supply_supplier *supplier = supply_keep_supplier(book, event->eik);
    (void)head;
    if (supplier == NULL || !prices_hold(event, tail)) {
        supply_keep_count(&book->refused);
        return;
    }
    for (uint32_t index = 0; index < event->count; index++) {
        supply_price_row row;
        memcpy(&row, tail.bytes + (size_t)index * ROW_BYTES, sizeof row);
        add_row(book, supplier, event, &row);
    }
}
