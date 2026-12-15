#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_STOCK_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_STOCK_H

    {.family = "recipes", .name = "list", .summary = "Menu products with their recipes; stock items with their sizes.",
     .tool = "list_recipes"},
    {.family = "recipes", .name = "get", .summary = "One product's recipe, or one stock item's size.", .tool = "get_recipe"},
    {.family = "recipes", .name = "set", .summary = "Set what one sold product drains from stock.", .tool = "set_recipe"},
    {.family = "recipes", .name = "remove", .summary = "Remove a product's recipe.", .tool = "remove_recipe"},
    {.family = "recipes", .name = "set_size", .summary = "Set a stock item's bottle or pack size.", .tool = "set_stock_size"},

#endif
