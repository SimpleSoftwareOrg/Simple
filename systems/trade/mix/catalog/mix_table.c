#include <stddef.h>

#include "systems/trade/mix/catalog/mix_catalog.h"

const declare_tool mix_rows[MIX_TOOLS] = {
    {.name = "get_sales_status",
     .title = "Show what sales detail is kept",
     .description = "Shows how many receipts and receipt lines this server keeps for the sales views, how many products "
                    "and categories it knows from the point of sale, and how many receipt lines named a product it does "
                    "not know. Read-only: it changes nothing and calls no outside system.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_receipts",
     .title = "List one night's receipts with their lines",
     .description = "Lists the receipts of one night from the point of sale, by time: the till, how it was paid, the tip "
                    "and each line with product, category, quantity, unit price and line total. Filter by register (door, "
                    "bar or other) and by hour; a long night comes in pages, continue with offset. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"the night, "
               "YYYY-MM-DD\"},\"register\":{\"type\":\"string\",\"enum\":[\"door\",\"bar\",\"other\"]},"
               "\"hour\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},\"offset\":{\"type\":\"integer\","
               "\"minimum\":0,\"maximum\":16384}},\"required\":[\"date\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_products",
     .title = "Show sales per product",
     .description = "Shows, per product, the quantity sold, the revenue and its share of bar income, for one night (date) "
                    "or for nights from and to (at most 62). Filter by category name. Says when the bar's receipt lines "
                    "and its payments disagree. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\"},\"from\":{\"type\":\"string\"},"
               "\"to\":{\"type\":\"string\"},\"category\":{\"type\":\"string\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_categories",
     .title = "Show sales per category",
     .description = "Shows, per point-of-sale category, the quantity sold, the revenue and its share, for one night (date) or "
                    "for nights from and to (at most 62), with comps at the door and tips apart. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\"},\"from\":{\"type\":\"string\"},"
               "\"to\":{\"type\":\"string\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_hours",
     .title = "Show one night's sales per hour",
     .description = "Shows one night's sales hour by hour, from noon to noon, split per category. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"the night, "
               "YYYY-MM-DD\"}},\"required\":[\"date\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "backfill_sales_lines",
     .title = "Read past receipt lines again from the point of sale",
     .description = "Asks the server to read again, from the point of sale, the receipt lines of past nights from and to "
                    "(YYYY-MM-DD, at most 92 nights), so the sales views cover them. It runs in the background, one call "
                    "every six seconds and never while an event is on, and may take hours; get_sales_status shows how far "
                    "it got. A new request replaces the one running. It changes no sales figure, only adds detail.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from\":{\"type\":\"string\",\"description\":\"the first "
               "night, YYYY-MM-DD\"},\"to\":{\"type\":\"string\",\"description\":\"the last night, YYYY-MM-DD\"}},"
               "\"required\":[\"from\",\"to\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_sales_attendance",
     .title = "Show one night's attendance by entry price and comps",
     .description = "Shows, for one night (date) or one hour of it (hour), the visitors counted from the entry products: per "
                    "product and price the paid entries and their revenue, the comps (entry products at 0 on the door till), "
                    "the total, and income, bar income and receipts per visitor. Entry products are every product of the "
                    "point-of-sale category named \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 plus those set with set_sales_entries. "
                    "Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"the night, "
               "YYYY-MM-DD\"},\"hour\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23}},\"required\":[\"date\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_nights",
     .title = "Show attendance and income per night",
     .description = "Shows, for each night from and to (YYYY-MM-DD, at most 62 nights) that has sales, the paid entries, the "
                    "comps, the visitors, income, bar income, receipts and income and bar income per visitor, then the "
                    "totals over the range. It counts entry products as list_sales_attendance does. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from\":{\"type\":\"string\",\"description\":\"the first "
               "night, YYYY-MM-DD\"},\"to\":{\"type\":\"string\",\"description\":\"the last night, YYYY-MM-DD\"}},"
               "\"required\":[\"from\",\"to\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_sales_entries",
     .title = "Set which products are entries",
     .description = "Sets the products the attendance views count as entries in addition to every product of the "
                    "point-of-sale category named \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4, by their point-of-sale product numbers "
                    "(at most 8, each once); the list replaces the one set before. An empty list leaves the category alone. "
                    "It changes no sales figure.",
     .schema = "{\"type\":\"object\",\"properties\":{\"products\":{\"type\":\"array\",\"maxItems\":8,\"uniqueItems\":"
               "true,\"items\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4294967295}}},\"required\":[\"products\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
};

const declare_table mix_table = {
    .tools = mix_rows,
    .tool_count = MIX_TOOLS,
};
