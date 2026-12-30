#ifndef SYSTEMS_TRADE_MIX_MIX_VIEWS_TESTS_MIX_VIEWS_FIXTURE_H
#define SYSTEMS_TRADE_MIX_MIX_VIEWS_TESTS_MIX_VIEWS_FIXTURE_H

#include "systems/trade/mix/mix_views/tests/mix_views_bench.h"

enum { NIGHT = 20462, BEER = 10, SPIRITS = 11, LAGER = 501, RUM = 502, ENTRY = 503 };

static const mix_kit_line lager_and_rum[] = {{"1001", 2000, 900, 0}, {"1002", 1000, 600, 0}, {"9001", 1000, 100, MIX_LINE_TIP}};
static const mix_kit_line one_entry[] = {{"2001", 1000, 1000, 0}};
static const mix_kit_line a_comp[] = {{"2001", 1000, 0, 0}};
static const mix_kit_line three_lagers[] = {{"1001", 3000, 1350, 0}};
static const mix_kit_line a_stranger[] = {{"7777", 1000, 250, 0}};

static mix_sales_book *stock_menu(void) {
    mix_sales_book *book = mix_sales_kit_reset();
    kit_category(BEER, "Beer");
    kit_category(SPIRITS, "Spirits");
    kit_item("1001", LAGER, BEER);
    kit_item("1002", RUM, SPIRITS);
    kit_item("2001", ENTRY, 0);
    kit_item_name(LAGER, "Lager");
    kit_item_name(RUM, "Rum");
    kit_item_name(ENTRY, "Entry");
    return book;
}

static mix_sales_book *stock_night(void) {
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 41, .night = NIGHT, .minutes_after_noon = 670, .reg = MIX_REG_BAR,
                                .status = MIX_STATUS_NORMAL, .count = 3, .lines = lager_and_rum});
    views_sell(&(views_receipt){.receipt = 42, .night = NIGHT, .minutes_after_noon = 605, .reg = MIX_REG_DOOR,
                                .status = MIX_STATUS_NORMAL, .count = 1, .lines = one_entry});
    views_sell(&(views_receipt){.receipt = 43, .night = NIGHT, .minutes_after_noon = 610, .reg = MIX_REG_DOOR,
                                .status = MIX_STATUS_NORMAL, .count = 1, .lines = a_comp});
    views_sell(&(views_receipt){.receipt = 44, .night = NIGHT, .minutes_after_noon = 790, .reg = MIX_REG_BAR,
                                .status = MIX_STATUS_DELETED, .count = 1, .lines = three_lagers});
    views_sell(&(views_receipt){.receipt = 45, .night = NIGHT + 1, .minutes_after_noon = 700, .reg = MIX_REG_BAR,
                                .status = MIX_STATUS_NORMAL, .count = 1, .lines = three_lagers});
    views_sell(&(views_receipt){.receipt = 46, .night = NIGHT, .minutes_after_noon = 780, .reg = MIX_REG_BAR,
                                .status = MIX_STATUS_NORMAL, .count = 1, .lines = a_stranger});
    kit_money(41, NIGHT, 1600, 100);
    return book;
}

#endif
