#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_POS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_POS_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_pos[] = {
    {.action = "pos.list_products", .kind = MAY_BASIC},
    {.action = "pos.list_categories", .kind = MAY_BASIC},
    {.action = "pos.product", .kind = MAY_BASIC},
    {.action = "pos.add_product", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "pos.update_product", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "pos.remove_product", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "pos.restore_product", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "pos.check_changes", .kind = MAY_BASIC},
    {.action = "pos.waiting_groups", .kind = MAY_OWNER},
    {.action = "pos.add_category", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "pos.update_category", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
    {.action = "pos.remove_category", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_STOCK, .level = MAY_CHANGE}}},
};

static const front_why front_whys_pos[] = {
    {.action = "pos.list_products", .why = "The menu and its prices, which guests see too."},
    {.action = "pos.list_categories", .why = "The groups of the menu, no figures of sales."},
    {.action = "pos.product", .why = "One product of the menu with its price, which guests see too."},
    {.action = "pos.add_product", .why = "Puts something on sale."},
    {.action = "pos.update_product", .why = "Changes a price or a name on the till."},
    {.action = "pos.remove_product", .why = "Takes something off sale."},
    {.action = "pos.restore_product", .why = "Puts something back on sale."},
    {.action = "pos.check_changes", .why = "Whether a change of the menu has arrived on the till."},
    {.action = "pos.waiting_groups", .why = "What the till has not taken yet of the groups, and why it refused."},
    {.action = "pos.add_category", .why = "Changes the menu on the till."},
    {.action = "pos.update_category", .why = "Changes the menu on the till."},
    {.action = "pos.remove_category", .why = "Changes the menu on the till."},
};

#endif
