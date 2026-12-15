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
};

const declare_table mix_table = {
    .tools = mix_rows,
    .tool_count = MIX_TOOLS,
};
