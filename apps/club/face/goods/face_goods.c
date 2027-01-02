#include "apps/club/face/goods/face_goods.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"

enum { GOODS_MILLI = 1000, GOODS_HALF = 2, GOODS_WORD_BITS = 64 };

static bool states_there(const face_goods_states *states) {
    return states->sales != NULL && states->supply != NULL && states->nights != NULL && states->recipes != NULL && states->sold != NULL;
}

static uint32_t place_of(const face_goods_scratch *scratch, uint32_t product) {
    uint32_t low = 0;
    uint32_t high = scratch->product_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / GOODS_HALF;
        if (scratch->products[middle] < product) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static bool is_ticket(const face_goods_states *states, const face_goods_scratch *scratch, uint32_t product) {
    if (scratch->ticket_count == 0u || product == 0u) return false;
    for (uint32_t item = 1; item <= states->menu->item_count && item <= MIX_SALES_ITEMS; item++) {
        if (scratch->tickets[item] != 0u && states->menu->items[item - 1u].pos_id == product) return true;
    }
    return false;
}

static uint8_t kind_of(const face_goods_states *states, const face_goods_scratch *scratch, uint32_t product) {
    const trade_drain_recipe *recipe = recipes_book_recipe(states->recipes, product);
    if (is_ticket(states, scratch, product) || (recipe != NULL && recipe->count == 0u)) return FACE_GOODS_NO_STOCK;
    if (recipe != NULL || recipes_book_link(states->recipes, product) != NULL) return FACE_GOODS_BY_RECIPE;
    return FACE_GOODS_WITHOUT_RECIPE;
}

static bool take_product(const face_goods_states *states, face_goods_scratch *scratch, uint32_t product) {
    uint32_t place = place_of(scratch, product);
    uint32_t after = scratch->product_count - place;
    if (after > 0u && scratch->products[place] == product) return true;
    if (scratch->product_count >= FACE_GOODS_PRODUCTS) return false;
    memmove(&scratch->products[place + 1u], &scratch->products[place], after * sizeof scratch->products[0]);
    memmove(&scratch->kinds[place + 1u], &scratch->kinds[place], after * sizeof scratch->kinds[0]);
    scratch->products[place] = product;
    scratch->kinds[place] = kind_of(states, scratch, product);
    scratch->product_count++;
    if (scratch->kinds[place] == FACE_GOODS_WITHOUT_RECIPE) scratch->without_recipe++;
    return true;
}

__attribute__((noinline)) static bool take_sold(const face_goods_states *states, face_goods_scratch *scratch, int32_t night) {
    const recipes_sold_night *sold = recipes_sold_night_of(states->sold, night);
    if (sold == NULL) return true;
    for (uint32_t index = 0; index < sold->count && index < RECIPES_SOLD_PRODUCTS; index++) {
        if (!take_product(states, scratch, sold->lines[index].product)) return false;
    }
    return true;
}

static bool sold_nothing_from_stock(const face_goods_states *states, const face_goods_scratch *scratch, int32_t night) {
    const recipes_sold_night *sold = recipes_sold_night_of(states->sold, night);
    const mix_sales_night *till = states->menu == NULL ? NULL : mix_sales_night_of(states->menu, night);
    if (sold == NULL || till == NULL || till->unknown_lines != 0u) return false;
    if (sold->count == 0u || sold->count >= RECIPES_SOLD_PRODUCTS) return false;
    for (uint32_t index = 0; index < sold->count; index++) {
        if (scratch->kinds[place_of(scratch, sold->lines[index].product)] != FACE_GOODS_NO_STOCK) return false;
    }
    return true;
}

static bool held_whole(const supply_goods_total *total, int32_t place) {
    uint64_t bit = UINT64_C(1) << (place % GOODS_WORD_BITS);
    return (total->held_nights & bit) != 0u && ((total->incomplete_nights | total->older_nights) & bit) == 0u;
}

static bool sales_not_named(const face_goods_states *states, int32_t night) {
    const recipes_sold_night *sold = recipes_sold_night_of(states->sold, night);
    const mix_sales_night *till = states->menu == NULL ? NULL : mix_sales_night_of(states->menu, night);
    if (states->menu == NULL || sold == NULL) return true;
    return (till != NULL && till->unknown_lines != 0u) || sold->count >= RECIPES_SOLD_PRODUCTS;
}

static bool is_only_till_day(const face_goods_states *states, int32_t night) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event event;
    if (states->costs == NULL || costs_day_said(states->costs, night) != MONEY_COSTS_DAY_IS_TILL) return false;
    if (states->venue == NULL) return true;
    return !costs_night_next_event(states->venue, night, &cursor, &event);
}

static bool only_till_skips_goods(const face_goods_states *states, const money_sales_shared_night *sales, int32_t night) {
    const recipes_sold_night *sold = recipes_sold_night_of(states->sold, night);
    if (!is_only_till_day(states, night)) return false;
    return sales->source == MONEY_SOURCE_TOTALS || sold == NULL || sold->count == 0u;
}

__attribute__((noinline)) static bool without_goods(const face_goods_states *states, const face_goods_scratch *scratch, int32_t night, int32_t place) {
    const money_sales_shared_night *sales = money_sales_shared_night_of(states->sales, night);
    if (sales == NULL || sales->source == MONEY_SOURCE_NONE) return false;
    if (only_till_skips_goods(states, sales, night)) return false;
    if (sales->source == MONEY_SOURCE_TOTALS || sales_not_named(states, night)) return true;
    return !held_whole(&scratch->total, place) && !sold_nothing_from_stock(states, scratch, night);
}

static bool priced(const face_goods_scratch *scratch, const supply_night *kept, uint32_t stock) {
    uint32_t line = 0;
    for (uint32_t index = 0; index < scratch->night_sum.item_count; index++) {
        if (scratch->night_sum.items[index].stock == stock) return false;
    }
    while (line < kept->count && line < SUPPLY_NIGHT_LINES && kept->lines[line].stock != stock) line++;
    return line < kept->count && line < SUPPLY_NIGHT_LINES;
}

static bool covered(const face_goods_states *states, const face_goods_scratch *scratch, const supply_night *kept, uint32_t product) {
    const trade_drain_recipe *recipe = recipes_book_recipe(states->recipes, product);
    if (recipe == NULL) return priced(scratch, kept, product);
    for (uint32_t part = 0; part < recipe->count && part < TRADE_DRAIN_PARTS_MAX; part++) {
        if (!priced(scratch, kept, recipe->parts[part].stock)) return false;
    }
    return true;
}

static void price_night(const face_goods_states *states, face_goods_scratch *scratch, int32_t night) {
    supply_goods_books books = {.supply = states->supply, .nights = states->nights};
    scratch->night_sum.item_count = 0;
    if (scratch->sum.item_count > 0u) supply_goods_night(&books, night, &scratch->night_sum, &scratch->night_total);
}

static void take_line(const face_goods_states *states, face_goods_scratch *scratch, const supply_night *kept, const trade_drain_sold *line) {
    uint8_t kind = scratch->kinds[place_of(scratch, line->product)];
    if (kind == FACE_GOODS_NO_STOCK || line->quantity_milli <= 0) return;
    scratch->sold_milli += line->quantity_milli;
    if (kind == FACE_GOODS_BY_RECIPE && kept != NULL && covered(states, scratch, kept, line->product)) scratch->covered_milli += line->quantity_milli;
}

__attribute__((noinline)) static void take_cover(const face_goods_states *states, face_goods_scratch *scratch, int32_t night, int32_t place) {
    const recipes_sold_night *sold = recipes_sold_night_of(states->sold, night);
    const supply_night *kept = held_whole(&scratch->total, place) ? supply_nights_find(states->nights, night) : NULL;
    if (sold == NULL) return;
    if (kept != NULL) price_night(states, scratch, night);
    for (uint32_t index = 0; index < sold->count && index < RECIPES_SOLD_PRODUCTS; index++) {
        take_line(states, scratch, kept, &sold->lines[index]);
    }
}

static uint32_t whole_units(int64_t milli) {
    int64_t units = milli / GOODS_MILLI;
    uint32_t out = 0;
    if (units <= 0) return 0u;
    return core_narrow_u32((uint64_t)units, &out) ? out : UINT32_MAX;
}

static void say_cover(const face_goods_scratch *scratch, costs_month_goods *goods) {
    goods->units_sold = whole_units(scratch->sold_milli + GOODS_MILLI - 1);
    goods->units_covered = whole_units(scratch->covered_milli);
    if (scratch->covered_milli == scratch->sold_milli) goods->units_covered = goods->units_sold;
    goods->known = scratch->covered_milli > 0 || (scratch->sold_milli == 0 && goods->nights_without == 0u);
    if (!goods->known) goods->net_cents = 0;
}

static int32_t last_night(int32_t first, int32_t tonight) {
    int32_t last = first + eutime_month_days(first) - 1;
    return tonight < last ? tonight : last;
}

static bool begin(const face_goods_states *states, face_goods_scratch *scratch, supply_goods_nights span) {
    supply_goods_books books = {.supply = states->supply, .nights = states->nights};
    scratch->product_count = 0;
    scratch->without_recipe = 0;
    scratch->sold_milli = 0;
    scratch->covered_milli = 0;
    scratch->ticket_count = 0;
    if (!supply_goods_span(&books, span, &scratch->sum, &scratch->total) || scratch->total.known == 0u) return false;
    if (states->menu == NULL || states->entries == NULL) return true;
    memset(scratch->tickets, 0, sizeof scratch->tickets);
    mix_attend_mark_entries(states->menu, states->entries, scratch->tickets);
    scratch->ticket_count = mix_attend_marked(scratch->tickets);
    return true;
}

costs_month_goods face_goods_month(const face_goods_states *states, int32_t first, int32_t tonight, face_goods_scratch *scratch) {
    costs_month_goods goods = {0};
    supply_goods_nights span = {.first = first, .last = last_night(first, tonight)};
    if (!states_there(states) || span.last < span.first || !begin(states, scratch, span)) return goods;
    for (int32_t place = 0; place <= span.last - span.first; place++) {
        if (!take_sold(states, scratch, span.first + place)) return (costs_month_goods){0};
        take_cover(states, scratch, span.first + place, place);
        goods.nights_without += without_goods(states, scratch, span.first + place, place) ? 1u : 0u;
    }
    goods.net_cents = scratch->total.net_cents;
    goods.items_without_price = scratch->total.uncosted_items;
    goods.products_without_recipe = scratch->without_recipe;
    say_cover(scratch, &goods);
    return goods;
}
