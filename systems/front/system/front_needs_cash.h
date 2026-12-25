#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_CASH_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_CASH_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_cash[] = {
    {.action = "cash.list", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "cash.balance", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "cash.summary", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "cash.counts", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "cash.add", .kind = MAY_AREA, .rule = MAY_ANY, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_TILL, .level = MAY_CHANGE}}},
    {.action = "cash.void", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}}},
    {.action = "cash.count", .kind = MAY_AREA, .rule = MAY_ANY, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_TILL, .level = MAY_CHANGE}}},
    {.action = "cash.book_till", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}}},
};

static const front_why front_whys_cash[] = {
    {.action = "cash.list", .why = "Shows every line of the cash book."},
    {.action = "cash.balance", .why = "Shows how much cash there is."},
    {.action = "cash.summary", .why = "Shows the cash of many nights in sums."},
    {.action = "cash.counts", .why = "Shows counts and what was missing."},
    {.action = "cash.add", .why = "Whoever closes the night books cash without the other right."},
    {.action = "cash.void", .why = "Changes what the cash book says of a night."},
    {.action = "cash.count", .why = "Whoever closes the night counts the cash without the other right."},
    {.action = "cash.book_till", .why = "Books the takings of a night, a sum that has to be known for it."},
};

#endif
