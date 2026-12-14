#include <stddef.h>

#include "systems/house/knowhow/catalog/knowhow_catalog.h"

const declare_tool knowhow_rows[KNOWHOW_TOOLS] = {
    {.name = "get_knowhow_status",
     .title = "Show the state of the know-how base",
     .description = "Shows whether the know-how base is open yet and how many facts from the rest of the server it has "
                    "received so far: people, calendar, staff roles, notification answers and stored texts. Read-only: it "
                    "changes nothing and calls no outside system.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
};

const declare_table knowhow_table = {
    .tools = knowhow_rows,
    .tool_count = KNOWHOW_TOOLS,
};
