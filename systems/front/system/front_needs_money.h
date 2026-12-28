#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_MONEY_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_MONEY_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_money[] = {
    {.action = "money.get", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "money.list", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "money.set_forecast", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}}},
    {.action = "money.set_income", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.night", .kind = MAY_OWNER},
    {.action = "money.night_bar", .kind = MAY_OWNER},
    {.action = "money.night_door", .kind = MAY_OWNER},
};

static const front_why front_whys_money[] = {
    {.action = "money.get", .why = "Shows the takings of a night."},
    {.action = "money.list", .why = "Shows the takings of many nights."},
    {.action = "money.set_forecast", .why = "Changes the figure a night is compared with."},
    {.action = "money.set_income", .why = "Changes what a past night has earned."},
    {.action = "money.night", .why = "What came in on one night, and the tips."},
    {.action = "money.night_bar", .why = "What the bar sold on one night."},
    {.action = "money.night_door", .why = "The tickets of one night."},
};

#endif
