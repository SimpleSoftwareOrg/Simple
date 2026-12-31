#include <stddef.h>

#include "systems/trade/mix/catalog/mix_catalog.h"

const declare_tool mix_rows[MIX_TOOLS] = {
    {.name = "get_sales_status",
     .title = "Show what sales detail is kept",
     .description = "Shows how many receipts and receipt lines this server keeps for the sales views, how many products "
                    "and categories it knows from the point of sale, and how many receipt lines named a product it does "
                    "not know. Read-only: it changes nothing and calls no outside system.",
     .schema = "{\"type\":\"object\",\"properties\":{}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_receipts",
     .title = "List one night's receipts with their lines",
     .description = "Lists the receipts of one night from the point of sale, by time: the till, how it was paid, the tip "
                    "and each line with product, category, quantity, unit price and line total. Filter by register (door, "
                    "bar or other) and by hour; a long night comes in pages, continue with offset. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"the night, "
               "YYYY-MM-DD\"},\"register\":{\"type\":\"string\",\"enum\":[\"door\",\"bar\",\"other\"]},"
               "\"hour\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},\"offset\":{\"type\":\"integer\","
               "\"minimum\":0,\"maximum\":16384}},\"required\":[\"date\"]}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_products",
     .title = "Show sales per product",
     .description = "Shows, per product, the quantity sold, the revenue and its share of bar income, for one night (date) "
                    "or for nights from_date to to_date (at most 62). Filter by category name. Says when the bar's receipt lines "
                    "and its payments disagree. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\"},\"from_date\":{\"type\":\"string\"},"
               "\"to_date\":{\"type\":\"string\"},\"category\":{\"type\":\"string\"}}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_categories",
     .title = "Show sales per category",
     .description = "Shows, per point-of-sale category, the quantity sold, the revenue and its share, for one night (date) or "
                    "for nights from_date to to_date (at most 62), with comps at the door and tips apart. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\"},\"from_date\":{\"type\":\"string\"},"
               "\"to_date\":{\"type\":\"string\"}}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_hours",
     .title = "Show one night's sales per hour",
     .description = "Shows one night's sales hour by hour, from noon to noon, split per category. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"the night, "
               "YYYY-MM-DD\"}},\"required\":[\"date\"]}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "backfill_sales_lines",
     .title = "Read past receipt lines again from the point of sale",
     .description = "Asks the server to read again, from the point of sale, the receipt lines of past nights from_date to to_date "
                    "(YYYY-MM-DD, at most 92 nights), so the sales views cover them. It runs in the background, one call "
                    "every six seconds and never while an event is on, and may take hours; get_sales_status shows how far "
                    "it got. A new request replaces the one running. It changes no sales figure, only adds detail.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"the first "
               "night, YYYY-MM-DD\"},\"to_date\":{\"type\":\"string\",\"description\":\"the last night, YYYY-MM-DD\"}},"
               "\"required\":[\"from_date\",\"to_date\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_sales_attendance",
     .title = "Show one night's attendance by entry price and comps",
     .description = "Shows, for one night (date) or one hour of it (hour), the visitors counted from the entry products and set_free_entrances: per "
                    "product and price the paid entries and their revenue, the comps (entry products at 0 on the door till), "
                    "the total, and income, bar income and receipts per visitor. Entry products are every product of the "
                    "point-of-sale category named \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 plus those set with set_sales_entries. "
                    "Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"the night, "
               "YYYY-MM-DD\"},\"hour\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23}},\"required\":[\"date\"]}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_sales_nights",
     .title = "Show attendance and income per night",
     .description = "Shows, for each night from_date to to_date (YYYY-MM-DD, at most 62 nights) that has sales, the paid entries, the "
                    "comps, the visitors, income, bar income, receipts and income and bar income per visitor, then the "
                    "totals over the range. It counts entry products as list_sales_attendance does. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"the first "
               "night, YYYY-MM-DD\"},\"to_date\":{\"type\":\"string\",\"description\":\"the last night, YYYY-MM-DD\"}},"
               "\"required\":[\"from_date\",\"to_date\"]}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_sales_entries",
     .title = "Set which products are entries",
     .description = "Sets the products the attendance views count as entries in addition to every product of the "
                    "point-of-sale category named \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4, by their point-of-sale product numbers "
                    "(at most 8, each once); the list replaces the one set before. An empty list leaves the category alone. "
                    "It changes no sales figure.",
     .schema = "{\"type\":\"object\",\"properties\":{\"products\":{\"type\":\"array\",\"maxItems\":8,\"uniqueItems\":"
               "true,\"items\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4294967295}}},\"required\":[\"products\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_sales_scheme",
     .title = "Set the visitors per entry ticket for a series or a night",
     .description = "Sets how many visitors each entry ticket stands for, for every event of a calendar series (series_id, the id "
                    "the calendar tools show) or for one night (date). Each row has a product (a point-of-sale product "
                    "number), a price in euro or both, the visitors one ticket stands for (1 to 10) and who it is for. A "
                    "night's scheme wins over its series; a row with a product wins over a row with a price alone. from_date "
                    "starts a series scheme on a later night and keeps the older one before it. The rows replace the ones set "
                    "before; an empty list removes the scheme. It changes no sales figure, only the visitors counted, on past "
                    "nights too.",
     .schema = "{\"type\":\"object\",\"properties\":{\"series_id\":{\"type\":\"string\",\"description\":\"a series id; give "
               "this or date\"},\"date\":{\"type\":\"string\",\"description\":\"one night, YYYY-MM-DD\"},\"from_date\":{\"type\":"
               "\"string\",\"description\":\"with series_id: the first night it holds, YYYY-MM-DD\"},\"rows\":{\"type\":\"array\","
               "\"maxItems\":8,\"items\":{\"type\":\"object\",\"properties\":{\"who\":{\"type\":\"string\",\"description\":"
               "\"who the ticket is for, at most 31 bytes\"},\"product\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":"
               "4294967295},\"price\":{\"type\":[\"number\",\"string\"],\"description\":\"euro, 0 to 1000\"},\"visitors\":"
               "{\"type\":\"integer\",\"minimum\":1,\"maximum\":10}},\"required\":[\"visitors\"],\"additionalProperties\":"
               "false}}},\"required\":[\"rows\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_sales_schemes",
     .title = "Show the price schemes of the door",
     .description = "Shows every price scheme set with set_sales_scheme (the visitors one entry ticket stands for), per series "
                    "and per night, and the series with an event in the last 30 or the next 60 days that have none. "
                    "Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_free_entrances",
     .title = "Set free entrances entered by hand for a night",
     .description = "Sets how many people came in free on a past or running night (date, YYYY-MM-DD) when the till does not "
                    "know them (people, 0 to 2000; 0 takes the entry back), with an optional reason (at most 200 bytes). "
                    "Shows what stood before, what stands now and the visitors of the night with it. The same number again "
                    "writes nothing, unless the reason is another one; a new number without a reason drops the old reason. "
                    "It changes no sales figure, only the visitors counted.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"the night, "
               "YYYY-MM-DD\"},\"people\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2000,\"description\":\"free "
               "entrances, 0 takes the entry back\"},\"reason\":{\"type\":\"string\",\"maxLength\":200,\"description\":"
               "\"optional note, at most 200 bytes\"}},\"required\":[\"date\",\"people\"]}",
     .annotations = DECLARE_IDEMPOTENT},
};

const declare_table mix_table = {
    .tools = mix_rows,
    .tool_count = MIX_TOOLS,
};
