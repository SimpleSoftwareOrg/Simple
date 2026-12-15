#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { RECIPES_FAMILY_INDEX = 17, SUPPLY_FAMILY_INDEX = 18, RECIPES_ACTION_FIRST = 105, RECIPES_ACTION_COUNT = 7, SUPPLY_ACTION_FIRST = 112,
       SUPPLY_ACTION_COUNT = 8, BACKFILL_ACTION_INDEX = 120, RESTOCK_ACTION_FIRST = 121, RESTOCK_ACTION_COUNT = 3 };

static void t_the_supply_family_row_is_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[SUPPLY_FAMILY_INDEX];
    CHECK_EQ_U64(test, SUPPLY_FAMILY_INDEX, RECIPES_FAMILY_INDEX + 1u);
    CHECK_EQ_U64(test, FRONT_FAMILIES, SUPPLY_FAMILY_INDEX + 1u);
    CHECK_EQ_STR(test, family->name, "supply");
    CHECK_EQ_STR(test, family->title, "Supply and prices");
    CHECK_EQ_STR(test, family->summary,
                 "Suppliers, their articles and net pack prices, from price lists and invoice lines. Changes are immediate.");
    CHECK_EQ_U64(test, family->order, SUPPLY_FAMILY_INDEX);
}

static void t_the_supply_action_rows_are_pinned(ctest_t *test) {
    static const char *const names[SUPPLY_ACTION_COUNT] = {"set_invoice_lines", "invoice_lines", "suppliers", "set_supplier",
                                                           "articles",          "set_article",   "submit_prices", "prices"};
    static const char *const tools[SUPPLY_ACTION_COUNT] = {"submit_invoice_lines", "get_invoice_lines", "list_suppliers",
                                                           "set_supplier",         "list_articles",     "set_article",
                                                           "submit_prices",        "get_prices"};
    static const char *const summaries[SUPPLY_ACTION_COUNT] = {
        "Record the article lines of one read supplier invoice.",
        "The kept article lines of one invoice, with their net total.",
        "The suppliers whose prices are kept.",
        "Add a supplier by its EIK, or rename it.",
        "One supplier's articles with pack, stock item and latest price.",
        "Add or change one article of a supplier.",
        "Record net pack prices from a supplier's price list.",
        "One article's price history, or each article's latest price."};
    CHECK_EQ_U64(test, SUPPLY_ACTION_FIRST, RECIPES_ACTION_FIRST + RECIPES_ACTION_COUNT);
    for (uint16_t index = 0; index < SUPPLY_ACTION_COUNT; index++) {
        const declare_action *action = &front_table.actions[SUPPLY_ACTION_FIRST + index];
        CHECK_EQ_STR(test, action->family, "supply");
        CHECK_EQ_STR(test, action->name, names[index]);
        CHECK_EQ_STR(test, action->summary, summaries[index]);
        CHECK_EQ_STR(test, action->tool, tools[index]);
    }
}

static void t_the_restock_rows_follow_the_backfill_and_close_the_table(ctest_t *test) {
    static const char *const names[RESTOCK_ACTION_COUNT] = {"restock", "contribution", "order"};
    static const char *const tools[RESTOCK_ACTION_COUNT] = {"get_restock_cost", "get_contribution", "get_restock_order"};
    static const char *const summaries[RESTOCK_ACTION_COUNT] = {
        "What some nights' drained stock costs to restock, net and with VAT.",
        "Net income less staff and restock per night, also per visitor.",
        "Whole packs to order from one supplier to restock some nights."};
    CHECK_EQ_U64(test, FRONT_ACTIONS, RESTOCK_ACTION_FIRST + RESTOCK_ACTION_COUNT);
    CHECK_EQ_U64(test, RESTOCK_ACTION_FIRST, BACKFILL_ACTION_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[BACKFILL_ACTION_INDEX].name, "backfill");
    for (uint16_t index = 0; index < RESTOCK_ACTION_COUNT; index++) {
        const declare_action *action = &front_table.actions[RESTOCK_ACTION_FIRST + index];
        CHECK_EQ_STR(test, action->family, "supply");
        CHECK_EQ_STR(test, action->name, names[index]);
        CHECK_EQ_STR(test, action->summary, summaries[index]);
        CHECK_EQ_STR(test, action->tool, tools[index]);
    }
}

CTEST_SUITE("front_supply_rows", {"the_supply_family_row_is_pinned", t_the_supply_family_row_is_pinned},
            {"the_supply_action_rows_are_pinned", t_the_supply_action_rows_are_pinned},
            {"the_restock_rows_follow_the_backfill_and_close_the_table",
             t_the_restock_rows_follow_the_backfill_and_close_the_table})
