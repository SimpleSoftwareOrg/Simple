#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SUPPLY_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SUPPLY_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_supply[] = {
    {.action = "supply.set_invoice_lines", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "supply.invoice_lines", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE},
              {.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "supply.suppliers", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
    {.action = "supply.set_supplier", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "supply.articles", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
    {.action = "supply.set_article", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "supply.submit_prices", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "supply.prices", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
    {.action = "supply.restock", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
    {.action = "supply.contribution", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE},
              {.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
    {.action = "supply.order", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
};

static const front_why front_whys_supply[] = {
    {.action = "supply.set_invoice_lines", .why = "Writes prices for the stock from an invoice of the books."},
    {.action = "supply.invoice_lines", .why = "Shows the lines of an invoice of the books."},
    {.action = "supply.suppliers", .why = "Shows who the club buys from."},
    {.action = "supply.set_supplier", .why = "Changes the list of suppliers."},
    {.action = "supply.articles", .why = "Shows what the club pays for its goods."},
    {.action = "supply.set_article", .why = "Changes what a supplier's article fills up."},
    {.action = "supply.submit_prices", .why = "Changes what goods cost."},
    {.action = "supply.prices", .why = "Shows what the club pays for its goods."},
    {.action = "supply.restock", .why = "Shows what the goods of a night cost."},
    {.action = "supply.contribution", .why = "Shows takings, pay and goods of a night side by side."},
    {.action = "supply.order", .why = "Shows what to buy and what it costs."},
};

#endif
