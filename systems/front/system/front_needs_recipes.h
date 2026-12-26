#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_RECIPES_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_RECIPES_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_recipes[] = {
    {.action = "recipes.list", .kind = MAY_BASIC},
    {.action = "recipes.get", .kind = MAY_BASIC},
    {.action = "recipes.set", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "recipes.remove", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "recipes.set_size", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "recipes.missing", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
    {.action = "recipes.drain", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_SEE}}},
};

static const front_why front_whys_recipes[] = {
    {.action = "recipes.list", .why = "Everybody at the bar mixes by the recipes."},
    {.action = "recipes.get", .why = "Everybody at the bar mixes by the recipes."},
    {.action = "recipes.set", .why = "Changes what a drink takes from stock."},
    {.action = "recipes.remove", .why = "Changes what a drink takes from stock."},
    {.action = "recipes.set_size", .why = "Changes how stock is counted."},
    {.action = "recipes.missing", .why = "Shows how many of a product were sold."},
    {.action = "recipes.drain", .why = "Shows what was used, which tells roughly what was sold."},
};

#endif
