#ifndef APPS_CLUB_FACE_GOODS_FACE_GOODS_H
#define APPS_CLUB_FACE_GOODS_FACE_GOODS_H

#include <stdint.h>

#include "systems/money/money/view_month/view_month_sheet.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"
#include "systems/trade/supply/supply_report/supply_report_goods.h"

enum { FACE_GOODS_PRODUCTS = 1024 };

enum { FACE_GOODS_NO_STOCK = 1, FACE_GOODS_BY_RECIPE = 2, FACE_GOODS_WITHOUT_RECIPE = 3 };

typedef struct face_goods_states {
    const money_sales_shared_sales *sales;
    const supply_book *supply;
    const supply_nights_book *nights;
    const recipes_book *recipes;
    const recipes_sold_book *sold;
    const mix_sales_book *menu;
    const mix_attend_book *entries;
    const costs_book *costs;
    const money_venue_venue *venue;
} face_goods_states;

typedef struct face_goods_scratch {
    supply_goods_scratch sum;
    supply_goods_total total;
    supply_goods_scratch night_sum;
    supply_goods_total night_total;
    int64_t sold_milli;
    int64_t covered_milli;
    uint32_t products[FACE_GOODS_PRODUCTS];
    uint32_t product_count;
    uint32_t without_recipe;
    uint32_t ticket_count;
    uint8_t kinds[FACE_GOODS_PRODUCTS];
    uint8_t tickets[MIX_SALES_ITEMS + 1];
} face_goods_scratch;

__attribute__((warn_unused_result)) costs_month_goods face_goods_month(const face_goods_states *states, int32_t first, int32_t tonight,
                                                                       face_goods_scratch *scratch);

#endif
