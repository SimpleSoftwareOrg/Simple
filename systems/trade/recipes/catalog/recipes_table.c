#include <stddef.h>

#include "systems/trade/recipes/catalog/recipes_catalog.h"

static const char recipes_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":[\"string\",\"integer\"],\"description\":\"Only products of this "
    "POS category, by its name or number.\"},\"missing_only\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Only menu "
    "products that have no recipe yet.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"Skip this "
    "many products. A list cut at the size limit ends with the offset of the next product.\"}},\"additionalProperties\":false}";

static const char recipes_get_schema[] =
    "{\"type\":\"object\",\"properties\":{\"product\":{\"type\":[\"integer\",\"string\"],\"description\":\"The POS product id.\"}},"
    "\"required\":[\"product\"],\"additionalProperties\":false}";

static const char recipes_set_schema[] =
    "{\"type\":\"object\",\"properties\":{\"product\":{\"type\":[\"integer\",\"string\"],\"description\":\"The POS product id of the "
    "menu product.\"},\"components\":{\"type\":\"array\",\"maxItems\":8,\"description\":\"What one sold product drains; an empty list "
    "marks a product that uses no stock.\",\"items\":{\"type\":\"object\",\"properties\":{\"stock\":{\"type\":[\"integer\",\"string\"],"
    "\"description\":\"The POS product id of a stock item (a product in a Stock: category), or the stock id of a supplier "
    "article: a bottled drink's product id (0.4 pieces for 80 ml of a 200 ml bottle), or an id of your own from "
    "1000000000.\"},\"amount\":{\"type\":[\"number\","
    "\"string\"],\"description\":\"Millilitres or pieces, more than 0, at most 10000, at most three decimals.\"},\"unit\":{\"type\":"
    "\"string\",\"enum\":[\"ml\",\"piece\"],\"description\":\"Must be the unit of the stock item's size when given.\"}},\"required\":"
    "[\"stock\",\"amount\"],\"additionalProperties\":false}}},\"required\":[\"product\",\"components\"],\"additionalProperties\":false}";

static const char recipes_remove_schema[] =
    "{\"type\":\"object\",\"properties\":{\"product\":{\"type\":[\"integer\",\"string\"],\"description\":\"The POS product id.\"}},"
    "\"required\":[\"product\"],\"additionalProperties\":false}";

static const char recipes_size_schema[] =
    "{\"type\":\"object\",\"properties\":{\"stock\":{\"type\":[\"integer\",\"string\"],\"description\":\"The POS product id of a stock "
    "item.\"},\"size\":{\"type\":[\"number\",\"string\"],\"description\":\"The bottle or pack: more than 0, at most 100000, at most "
    "three decimals.\"},\"unit\":{\"type\":\"string\",\"enum\":[\"ml\",\"piece\"]}},\"required\":[\"stock\",\"size\",\"unit\"],"
    "\"additionalProperties\":false}";

static const char recipes_nights_schema[] =
    "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"One night, YYYY-MM-DD (the night "
    "that starts on that day). Instead of from_date and to_date.\"},\"from_date\":{\"type\":\"string\",\"description\":\"The first night, "
    "YYYY-MM-DD.\"},\"to_date\":{\"type\":\"string\",\"description\":\"The last night, YYYY-MM-DD; at most 400 nights after from_date."
    "\"}},\"additionalProperties\":false}";

const declare_tool recipes_rows[RECIPES_TOOLS] = {
    {.name = "list_recipes",
     .title = "List recipes",
     .description = "Lists the menu products as the POS has them, in id order, with what one sold product drains from stock: "
                    "id | name | category | recipe. Stock items (products in a category whose name starts with \"Stock: \") "
                    "show their bottle or pack size instead. Read-only.",
     .schema = recipes_list_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_recipe",
     .title = "Show a recipe",
     .description = "Shows one product's recipe with each stock item's name and size, or a stock item's size and how many "
                    "recipes use it. Read-only.",
     .schema = recipes_get_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_recipe",
     .title = "Set a recipe",
     .description = "Sets what one sold menu product drains from stock: at most 8 stock items, each with an amount in ml or "
                    "pieces. Replaces the product's earlier recipe. Every stock item needs its size first (set_stock_size); "
                    "for a supplier article its pack is the size. "
                    "Needs a signed-in person. Immediate.",
     .schema = recipes_set_schema,
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "remove_recipe",
     .title = "Remove a recipe",
     .description = "Removes a product's recipe; the product then counts as sold without a recipe. Needs a signed-in "
                    "person. Immediate.",
     .schema = recipes_remove_schema,
     .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT},
    {.name = "set_stock_size",
     .title = "Set a stock item's size",
     .description = "Sets the bottle or pack size of a stock item in ml or pieces; drained amounts are also shown in whole "
                    "bottles or packs of it. The unit cannot change while recipes use the item. Needs a signed-in "
                    "person. Immediate.",
     .schema = recipes_size_schema,
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_missing_recipes",
     .title = "Sold without a recipe",
     .description = "Lists the products sold on a night or a range of nights that have neither a recipe nor a supplier article "
                    "of their own, with the quantity sold, "
                    "so their stock drain is unknown: id | name | category | sold. Sales come from the POS receipts of the "
                    "last 400 nights. Read-only.",
     .schema = recipes_nights_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_stock_drain",
     .title = "Stock drained",
     .description = "Shows what the sales of a night or a range of nights drained from stock by today's recipes: per stock "
                    "item the ml or pieces, in whole bottles or packs and the rest, and the totals per Stock category. "
                    "Items without a size are flagged. Read-only.",
     .schema = recipes_nights_schema,
     .annotations = DECLARE_READ_ONLY},
};

const declare_table recipes_table = {
    .tools = recipes_rows,
    .tool_count = RECIPES_TOOLS,
};
