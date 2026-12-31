#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_FAMILIES_TRADE_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_FAMILIES_TRADE_H

    {.name = "sales", .title = "Sales detail",
     .summary = "Sales per receipt and per product, from the point of sale. Reads, except set_entries, set_scheme and set_free "
               "(immediate; they change only how visitors are counted) and backfill (runs in the background without waiting; "
               "it only adds detail).", .order = 15},

#endif
