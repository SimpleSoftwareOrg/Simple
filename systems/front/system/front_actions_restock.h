#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_RESTOCK_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_RESTOCK_H

    {.family = "supply", .name = "restock", .summary = "What some nights' drained stock costs to restock, net and with VAT.",
     .tool = "get_restock_cost"},
    {.family = "supply", .name = "contribution", .summary = "Net income less staff and restock per night, also per visitor.",
     .tool = "get_contribution"},
    {.family = "supply", .name = "order", .summary = "Whole packs to order from one supplier to restock some nights.",
     .tool = "get_restock_order"},

#endif
