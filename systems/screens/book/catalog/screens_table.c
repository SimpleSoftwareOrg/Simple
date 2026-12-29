#include <stddef.h>

#include "systems/screens/book/catalog/screens_catalog.h"

static const char screens_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"enum\":[\"block\",\"page\"]}}}";

static const char screens_show_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":\"string\"},"
    "\"number\":{\"type\":\"integer\"},\"built_in\":{\"type\":\"boolean\"},\"from\":{\"type\":\"integer\"}}}";

static const char screens_guide_schema[] =
    "{\"type\":\"object\",\"properties\":{\"about\":{\"enum\":[\"start\",\"document\",\"reads\",\"actions\"]},"
    "\"read\":{\"type\":\"string\"}}}";

static const char screens_try_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":\"string\"},"
    "\"document\":{\"type\":[\"object\",\"string\"]},\"made_from\":{\"type\":\"integer\"},\"reason\":{\"type\":\"string\"}},"
    "\"required\":[\"kind\",\"name\",\"document\",\"reason\"]}";

static const char screens_keep_schema[] =
    "{\"type\":\"object\",\"properties\":{\"number\":{\"type\":\"integer\"},\"reason\":{\"type\":\"string\"},"
    "\"confirm\":{\"type\":\"boolean\"},\"seen\":{\"type\":\"integer\"}},\"required\":[\"number\"]}";

static const char screens_undo_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":\"string\"},"
    "\"number\":{\"type\":\"integer\"},\"reason\":{\"type\":\"string\"},\"seen\":{\"type\":\"integer\"}},"
    "\"required\":[\"kind\",\"name\"]}";

static const char screens_history_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":\"string\"}},"
    "\"required\":[\"kind\",\"name\"]}";

static const char screens_drop_schema[] =
    "{\"type\":\"object\",\"properties\":{\"number\":{\"type\":\"integer\"}},\"required\":[\"number\"]}";

const declare_tool screens_rows[SCREENS_TOOLS] = {
    {.name = "list_screens",
     .title = "List pages and blocks",
     .description = "Lists the pages and blocks with the number that stands, and the tries that wait. Owners only.",
     .schema = screens_list_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "show_screen",
     .title = "Show a page or block",
     .description = "Shows the JSON document of a page or block and its number. Owners only.",
     .schema = screens_show_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_screens_guide",
     .title = "How to write a page or block",
     .description = "Read this first: how these tools and the documents work. Owners only.",
     .schema = screens_guide_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "try_screen",
     .title = "Try a page or block",
     .description = "Checks a document and stores it as a try only owners see. Answers with its address or every fault. Owners only.",
     .schema = screens_try_schema},
    {.name = "keep_screen",
     .title = "Keep a try for everybody",
     .description = "Puts a try in place for everybody at once; without confirm it shows what would change. Owners only.",
     .schema = screens_keep_schema},
    {.name = "undo_screen",
     .title = "Go back to an earlier one",
     .description = "Goes one step back at once, or to a number of the history; 0 is the one in the program. Owners only.",
     .schema = screens_undo_schema},
    {.name = "get_screen_history",
     .title = "Show the history",
     .description = "Shows the last changes of a page or block: when, who and why. Owners only.",
     .schema = screens_history_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "drop_screen_try",
     .title = "Throw a try away",
     .description = "Throws a try or an earlier version away for good; what stands stays. Owners only.",
     .schema = screens_drop_schema},
};

const declare_table screens_table = {.tools = screens_rows, .tool_count = SCREENS_TOOLS};
