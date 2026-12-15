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
};

const declare_table mix_table = {
    .tools = mix_rows,
    .tool_count = MIX_TOOLS,
};
