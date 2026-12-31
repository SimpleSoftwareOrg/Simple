#include "systems/trade/mix/mix_free/mix_free.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"
#include "tools/fill/fill_tables.h"

static const fill_table tables[] = {
    {"trade", "recipes.book", "recipes", sizeof(recipes_book), offsetof(recipes_book, recipes),
     sizeof(((const recipes_book *)0)->recipes[0]), sizeof(((const recipes_book *)0)->recipes), FILL_PLACES, NULL},
    {"trade", "recipes.book", "sizes", sizeof(recipes_book), offsetof(recipes_book, sizes),
     sizeof(((const recipes_book *)0)->sizes[0]), sizeof(((const recipes_book *)0)->sizes), FILL_PLACES, NULL},
    {"trade", "recipes.book", "items", sizeof(recipes_book), offsetof(recipes_book, items),
     sizeof(((const recipes_book *)0)->items[0]), sizeof(((const recipes_book *)0)->items), FILL_PLACES, NULL},
    {"trade", "recipes.book", "categories", sizeof(recipes_book), offsetof(recipes_book, categories),
     sizeof(((const recipes_book *)0)->categories[0]), sizeof(((const recipes_book *)0)->categories), FILL_PLACES, NULL},
    {"trade", "recipes.book", "links", sizeof(recipes_book), offsetof(recipes_book, links),
     sizeof(((const recipes_book *)0)->links[0]), sizeof(((const recipes_book *)0)->links), FILL_PLACES, NULL},
    {"trade", "supply.book", "suppliers", sizeof(supply_book), offsetof(supply_book, suppliers),
     sizeof(((const supply_book *)0)->suppliers[0]), sizeof(((const supply_book *)0)->suppliers), FILL_PLACES, NULL},
    {"trade", "supply.book", "suppliers[0].articles", sizeof(supply_book), offsetof(supply_book, suppliers[0].articles),
     sizeof(((const supply_book *)0)->suppliers[0].articles[0]), sizeof(((const supply_book *)0)->suppliers[0].articles), FILL_PLACES, NULL},
    {"trade", "supply.book", "suppliers[1].articles", sizeof(supply_book), offsetof(supply_book, suppliers[1].articles),
     sizeof(((const supply_book *)0)->suppliers[1].articles[0]), sizeof(((const supply_book *)0)->suppliers[1].articles), FILL_PLACES, NULL},
    {"trade", "supply.staff", "events", sizeof(supply_staff_book), offsetof(supply_staff_book, events),
     sizeof(((const supply_staff_book *)0)->events[0]), sizeof(((const supply_staff_book *)0)->events), FILL_PLACES, NULL},
    {"trade", "supply.staff", "rows", sizeof(supply_staff_book), offsetof(supply_staff_book, rows),
     sizeof(((const supply_staff_book *)0)->rows[0]), sizeof(((const supply_staff_book *)0)->rows), FILL_PLACES, NULL},
    {"trade", "mix.schemes", "events", sizeof(mix_scheme_book), offsetof(mix_scheme_book, events),
     sizeof(((const mix_scheme_book *)0)->events[0]), sizeof(((const mix_scheme_book *)0)->events), FILL_PLACES, NULL},
    {"trade", "mix.schemes", "schemes", sizeof(mix_scheme_book), offsetof(mix_scheme_book, schemes),
     sizeof(((const mix_scheme_book *)0)->schemes[0]), sizeof(((const mix_scheme_book *)0)->schemes), FILL_PLACES, NULL},
    {"trade", "mix.free", "nights", sizeof(mix_free_book), offsetof(mix_free_book, nights),
     sizeof(((const mix_free_book *)0)->nights[0]), sizeof(((const mix_free_book *)0)->nights), FILL_PLACES, NULL},
    {"trade", "mix.free", "dropped", sizeof(mix_free_book), offsetof(mix_free_book, dropped),
     sizeof(((const mix_free_book *)0)->dropped), 0, FILL_LOST, NULL},
    {"trade", "mix.book", "items", sizeof(mix_sales_book), offsetof(mix_sales_book, items),
     sizeof(((const mix_sales_book *)0)->items[0]), sizeof(((const mix_sales_book *)0)->items), FILL_PLACES, NULL},
    {"trade", "mix.book", "categories", sizeof(mix_sales_book), offsetof(mix_sales_book, categories),
     sizeof(((const mix_sales_book *)0)->categories[0]), sizeof(((const mix_sales_book *)0)->categories), FILL_PLACES, NULL},
    {"trade", "mix.book", "nights", sizeof(mix_sales_book), offsetof(mix_sales_book, nights),
     sizeof(((const mix_sales_book *)0)->nights[0]), sizeof(((const mix_sales_book *)0)->nights), FILL_PLACES, NULL},
    {"trade", "mix.sold", "dropped", sizeof(mix_sold_book), offsetof(mix_sold_book, dropped),
     sizeof(((const mix_sold_book *)0)->dropped), 0, FILL_LOST, NULL},
    {"trade", "supply.book", "suppliers[2].articles", sizeof(supply_book), offsetof(supply_book, suppliers[2].articles),
     sizeof(((const supply_book *)0)->suppliers[2].articles[0]), sizeof(((const supply_book *)0)->suppliers[2].articles), FILL_PLACES, NULL},
    {"trade", "supply.book", "suppliers[3].articles", sizeof(supply_book), offsetof(supply_book, suppliers[3].articles),
     sizeof(((const supply_book *)0)->suppliers[3].articles[0]), sizeof(((const supply_book *)0)->suppliers[3].articles), FILL_PLACES, NULL},
};

const fill_list fill_trade = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
