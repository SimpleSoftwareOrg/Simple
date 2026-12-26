#include <stddef.h>

#include "systems/trade/supply/catalog/supply_catalog.h"

static const char supply_none_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char supply_supplier_schema[] =
    "{\"type\":\"object\",\"properties\":{\"eik\":{\"type\":\"string\",\"description\":\"The supplier's EIK, 9 or 13 digits.\"},"
    "\"name\":{\"type\":\"string\",\"description\":\"The supplier's name, 1 to 48 bytes.\"}},\"required\":[\"eik\",\"name\"],"
    "\"additionalProperties\":false}";

static const char supply_articles_schema[] =
    "{\"type\":\"object\",\"properties\":{\"supplier\":{\"type\":\"string\",\"description\":\"The supplier's EIK.\"},\"offset\":"
    "{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"Skip this many articles. A list cut at the size limit ends "
    "with the offset of the next article.\"}},\"required\":[\"supplier\"],\"additionalProperties\":false}";

static const char supply_article_schema[] =
    "{\"type\":\"object\",\"properties\":{\"supplier\":{\"type\":\"string\",\"description\":\"The supplier's EIK.\"},\"code\":"
    "{\"type\":\"string\",\"description\":\"The supplier's article code, 1 to 24 bytes, as on its invoices and price lists.\"},"
    "\"name\":{\"type\":\"string\",\"description\":\"The article's name, 1 to 48 bytes.\"},\"unit\":{\"type\":\"string\",\"enum\":"
    "[\"ml\",\"piece\"]},\"pack\":{\"type\":[\"number\",\"string\"],\"description\":\"What one pack holds in that unit: more than 0, "
    "at most 100000, at most three decimals (a 0.7 l bottle is 700 ml; a crate of 24 is 24 pieces).\"},\"stock\":{\"type\":"
    "[\"integer\",\"string\"],\"description\":\"The POS product id of the stock item it restocks, or of the drink "
    "itself when it is sold as bought: then one sold drains one piece. What the POS does not have gets an id of your own from "
    "1000000000, for recipes to name. Absent for none.\"}},"
    "\"required\":[\"supplier\",\"code\",\"name\",\"unit\",\"pack\"],\"additionalProperties\":false}";

static const char supply_prices_schema[] =
    "{\"type\":\"object\",\"properties\":{\"supplier\":{\"type\":\"string\",\"description\":\"The supplier's EIK.\"},\"effective\":"
    "{\"type\":\"string\",\"description\":\"The first day the prices hold, YYYY-MM-DD.\"},\"rows\":{\"type\":\"array\",\"maxItems\":64,"
    "\"items\":{\"type\":\"object\",\"properties\":{\"code\":{\"type\":\"string\",\"description\":\"The article code.\"},"
    "\"net_price\":{\"type\":[\"number\",\"string\"],\"description\":\"EUR net for one pack, at most two decimals.\"},"
    "\"vat_percent\":{\"type\":[\"number\",\"string\"],\"description\":\"0 to 100, at most one decimal.\"}},\"required\":[\"code\","
    "\"net_price\",\"vat_percent\"],\"additionalProperties\":false}}},\"required\":[\"supplier\",\"effective\",\"rows\"],"
    "\"additionalProperties\":false}";

static const char supply_get_prices_schema[] =
    "{\"type\":\"object\",\"properties\":{\"supplier\":{\"type\":\"string\",\"description\":\"The supplier's EIK.\"},\"code\":"
    "{\"type\":\"string\",\"description\":\"One article's code: its price history. Without it, each priced article's latest "
    "price.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"Without code: skip this many priced "
    "articles. A list cut at the size limit ends with the offset of the next one.\"}},\"required\":[\"supplier\"],"
    "\"additionalProperties\":false}";

static const char supply_range_schema[] =
    "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"One night, YYYY-MM-DD.\"},"
    "\"from_date\":{\"type\":\"string\",\"description\":\"The first night, YYYY-MM-DD; with to_date, instead of date.\"},\"to_date\":"
    "{\"type\":\"string\",\"description\":\"The last night, YYYY-MM-DD; at most 62 nights from from_date.\"}},"
    "\"additionalProperties\":false}";

static const char supply_order_schema[] =
    "{\"type\":\"object\",\"properties\":{\"supplier\":{\"type\":\"string\",\"description\":\"The supplier's EIK.\"},"
    "\"from_date\":{\"type\":\"string\",\"description\":\"The first night whose drain to restock, YYYY-MM-DD.\"},\"to_date\":"
    "{\"type\":\"string\",\"description\":\"The last night, YYYY-MM-DD; at most 62 nights from from_date.\"}},"
    "\"required\":[\"supplier\",\"from_date\",\"to_date\"],\"additionalProperties\":false}";

const declare_tool supply_rows[SUPPLY_TOOLS] = {
    {.name = "list_suppliers",
     .title = "List suppliers",
     .description = "Lists the suppliers whose prices are kept: EIK | name | articles. At most 4. Read-only.",
     .schema = supply_none_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_supplier",
     .title = "Set a supplier",
     .description = "Adds a supplier by its EIK, or renames it. At most 4 suppliers. Needs a signed-in person. Immediate.",
     .schema = supply_supplier_schema,
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_articles",
     .title = "List a supplier's articles",
     .description = "Lists one supplier's articles in the order they were added: code | name | pack | stock item | latest "
                    "net price. Read-only.",
     .schema = supply_articles_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_article",
     .title = "Set an article",
     .description = "Adds or changes one article of a supplier: its code, name, pack size in ml or pieces and the stock item "
                    "it restocks. At most 512 articles a supplier. Needs a signed-in person. Immediate.",
     .schema = supply_article_schema,
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "submit_prices",
     .title = "Submit price list rows",
     .description = "Records net pack prices from a supplier's price list, effective from a day: at most 64 rows a call. "
                    "Rows whose code is not an article of the supplier are named and not kept. Invoice lines count as "
                    "prices too, from their issue day. Needs a signed-in person. Immediate.",
     .schema = supply_prices_schema,
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "get_prices",
     .title = "Show prices",
     .description = "Shows one article's kept prices (at most 8, newest first, from price lists and invoices), or each "
                    "article's latest price for a supplier. Read-only.",
     .schema = supply_get_prices_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_restock_cost",
     .title = "Restock cost",
     .description = "What the stock drained on a night or nights costs to restock: per stock item the drained amount "
                    "times the article's latest net pack price effective on or before each night, net and with VAT; "
                    "items without an article or a price are named and not costed. Drained amounts come from the "
                    "recipes as they were when the night was last sent: a recipe or size change sends again the nights "
                    "of the last 400 days that it affects, and older nights keep the recipes they were sent with. The "
                    "last 256 nights with sales are kept; older ones are counted as not available. Read-only.",
     .schema = supply_range_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_contribution",
     .title = "Contribution",
     .description = "Per night and in total: net income (the night's sales of known menu items without tips, divided "
                    "by 1.20), staff pay (the shift rows of the night's event), restock cost (net, as get_restock_cost) "
                    "and what remains, also per visitor (the quantity of products in the menu category "
                    "\"\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4\""
                    ", comps included). The last 256 nights with sales are kept; an older night shows as not available and "
                    "is left out of the totals. Read-only.",
     .schema = supply_range_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_restock_order",
     .title = "Restock order",
     .description = "What to order from one supplier to restock the nights from_date to to_date: per article mapped to a stock item, "
                    "the drained amount in whole packs rounded up, and the cost at its latest net pack price. "
                    "Read-only.",
     .schema = supply_order_schema,
     .annotations = DECLARE_READ_ONLY},
};

const declare_table supply_table = {
    .tools = supply_rows,
    .tool_count = SUPPLY_TOOLS,
};
