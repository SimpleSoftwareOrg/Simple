#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

enum { PERMILLE = 1000, HALF = 2 };

bool supply_report_add(int64_t *sum, int64_t value) {
    if ((value > 0 && *sum > INT64_MAX - value) || (value < 0 && *sum < INT64_MIN - value)) return false;
    *sum += value;
    return true;
}

static int64_t magnitude_of(int64_t value) {
    return value < 0 ? -value : value;
}

bool supply_report_mul_div(int64_t value, int64_t times, int64_t over, int64_t *result) {
    int64_t product;
    int64_t rest;
    if (times < 0 || over <= 0 || value == INT64_MIN) return false;
    if (times > 0 && magnitude_of(value) > INT64_MAX / times) return false;
    product = value * times;
    *result = product / over;
    rest = magnitude_of(product % over);
    if (rest >= over - rest) *result += product < 0 ? -1 : 1;
    return true;
}

static bool fits(const supply_article *article, const recipes_drained_stock *line) {
    if (article->stock != line->stock || article->pack_milli <= 0) return false;
    return line->unit == SUPPLY_REPORT_NO_UNIT || article->unit == line->unit;
}

static void costed(supply_report_cost *cost, const supply_article *article, const supply_price *price, const recipes_drained_stock *line) {
    bool held = supply_report_mul_div(line->amount_milli, price->net_pack_cents, article->pack_milli, &cost->net_cents);
    held = held && supply_report_mul_div(cost->net_cents, PERMILLE + price->vat_permille, PERMILLE, &cost->gross_cents);
    cost->flags = held ? SUPPLY_REPORT_PRICED : SUPPLY_REPORT_TOO_LARGE;
    if (!held) {
        cost->net_cents = 0;
        cost->gross_cents = 0;
    }
}

static bool try_supplier(supply_report_cost *cost, const supply_supplier *supplier, const recipes_drained_stock *line, int32_t night) {
    uint32_t count = supplier->article_count < SUPPLY_KEEP_ARTICLES ? supplier->article_count : SUPPLY_KEEP_ARTICLES;
    for (uint32_t index = 0; index < count; index++) {
        const supply_article *article = &supplier->articles[index];
        const supply_price *price;
        if (!fits(article, line)) continue;
        price = supply_book_price_on(article, night);
        cost->flags = SUPPLY_REPORT_NO_PRICE;
        if (price == NULL) continue;
        cost->article = index & UINT16_MAX;
        costed(cost, article, price, line);
        return true;
    }
    return false;
}

supply_report_cost supply_report_price(const supply_book *book, const recipes_drained_stock *line, int32_t night) {
    supply_report_cost cost = {.flags = SUPPLY_REPORT_NO_ARTICLE};
    uint32_t count = book->supplier_count < SUPPLY_KEEP_SUPPLIERS ? book->supplier_count : SUPPLY_KEEP_SUPPLIERS;
    for (uint32_t index = 0; index < count; index++) {
        cost.supplier = index & UINT8_MAX;
        if (try_supplier(&cost, &book->suppliers[index], line, night)) return cost;
    }
    return cost;
}
