#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SALES_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SALES_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_sales[] = {
    {.action = "sales.status", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "sales.receipts", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "sales.products", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "sales.categories", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "sales.hours", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "sales.backfill", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}}},
    {.action = "sales.attendance", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "sales.nights", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "sales.set_entries", .kind = MAY_AREA, .rule = MAY_ANY, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_TILL, .level = MAY_CHANGE}}},
    {.action = "sales.set_scheme", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}}},
    {.action = "sales.schemes", .kind = MAY_BASIC},
    {.action = "sales.set_free", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}}},
};

static const front_why front_whys_sales[] = {
    {.action = "sales.status", .why = "The number of receipts tells how a night went."},
    {.action = "sales.receipts", .why = "Shows every receipt of a night."},
    {.action = "sales.products", .why = "Shows what was sold and for how much."},
    {.action = "sales.categories", .why = "Shows what was sold and for how much."},
    {.action = "sales.hours", .why = "Shows the sales of a night hour by hour."},
    {.action = "sales.backfill", .why = "Starts long work on the sales of past nights."},
    {.action = "sales.attendance", .why = "Shows visitors and takings of a night."},
    {.action = "sales.nights", .why = "Shows visitors and takings of many nights."},
    {.action = "sales.set_entries", .why = "Whoever closes the night says which products are entries."},
    {.action = "sales.set_scheme", .why = "Changes how visitors are counted, on past nights too."},
    {.action = "sales.schemes", .why = "How many guests one ticket lets in, which the door has to know."},
    {.action = "sales.set_free", .why = "Changes the free entrances and visitors counted for a night."},
};

#endif
