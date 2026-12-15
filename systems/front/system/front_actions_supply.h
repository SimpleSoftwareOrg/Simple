#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_SUPPLY_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_SUPPLY_H

    {.family = "supply", .name = "set_invoice_lines", .summary = "Record the article lines of one read supplier invoice.",
     .tool = "submit_invoice_lines"},
    {.family = "supply", .name = "invoice_lines", .summary = "The kept article lines of one invoice, with their net total.",
     .tool = "get_invoice_lines"},
    {.family = "supply", .name = "suppliers", .summary = "The suppliers whose prices are kept.", .tool = "list_suppliers"},
    {.family = "supply", .name = "set_supplier", .summary = "Add a supplier by its EIK, or rename it.", .tool = "set_supplier"},
    {.family = "supply", .name = "articles", .summary = "One supplier's articles with pack, stock item and latest price.",
     .tool = "list_articles"},
    {.family = "supply", .name = "set_article", .summary = "Add or change one article of a supplier.", .tool = "set_article"},
    {.family = "supply", .name = "submit_prices", .summary = "Record net pack prices from a supplier's price list.",
     .tool = "submit_prices"},
    {.family = "supply", .name = "prices", .summary = "One article's price history, or each article's latest price.",
     .tool = "get_prices"},

#endif
