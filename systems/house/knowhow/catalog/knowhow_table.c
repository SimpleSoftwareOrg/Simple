#include <stddef.h>

#include "systems/house/knowhow/catalog/knowhow_catalog.h"

static const char knowhow_status_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char knowhow_create_schema[] =
    "{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\",\"description\":\"1 to 160 bytes, no control "
    "characters.\"},\"body\":{\"type\":\"string\",\"description\":\"The text, Markdown, at most 60000 bytes; new line and tab are "
    "its only control characters.\"},\"steps\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"string\"},\"description\":"
    "\"Numbered steps, each 1 to 1000 bytes, together at most 16000.\"},\"tags\":{\"type\":\"array\",\"maxItems\":16,\"items\":"
    "{\"type\":\"string\"},\"description\":\"Each 1 to 64 bytes without commas, together at most 512.\"},\"category\":{\"type\":"
    "\"integer\",\"minimum\":0,\"maximum\":255,\"default\":0},\"access\":{\"type\":\"string\",\"enum\":[\"staff\",\"owners\"],"
    "\"default\":\"staff\",\"description\":\"Who may read it: all staff, or owners only.\"}},\"required\":[\"title\"],"
    "\"additionalProperties\":false}";

static const char knowhow_update_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"},\"title\":"
    "{\"type\":\"string\"},\"body\":{\"type\":\"string\"},\"steps\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":"
    "\"string\"}},\"tags\":{\"type\":\"array\",\"maxItems\":16,\"items\":{\"type\":\"string\"}},\"category\":{\"type\":\"integer\","
    "\"minimum\":0,\"maximum\":255},\"access\":{\"type\":\"string\",\"enum\":[\"staff\",\"owners\"]}},\"required\":[\"article\"],"
    "\"additionalProperties\":false}";

static const char knowhow_get_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"},\"version\":"
    "{\"type\":\"integer\",\"description\":\"An earlier version from get_knowhow_history; the current one when left out.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"Where the body starts; a long body ends with "
    "the offset of its next part.\"}},\"required\":[\"article\"],\"additionalProperties\":false}";

static const char knowhow_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255},\"tag\":{\"type\":"
    "\"string\",\"description\":\"Only articles with this tag, ignoring the case of A to Z.\"},\"offset\":{\"type\":\"integer\","
    "\"minimum\":0,\"default\":0}},\"additionalProperties\":false}";

static const char knowhow_search_schema[] =
    "{\"type\":\"object\",\"properties\":{\"text\":{\"type\":\"string\",\"description\":\"1 to 256 bytes, found in titles, "
    "bodies, steps and tags ignoring the case of Latin and Cyrillic letters.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,"
    "\"default\":0}},\"required\":[\"text\"],\"additionalProperties\":false}";

static const char knowhow_history_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"}},"
    "\"required\":[\"article\"],\"additionalProperties\":false}";

static const char knowhow_restore_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\"},\"version\":{\"type\":\"integer\",\"description\":"
    "\"The earlier version whose text becomes the new version.\"}},\"required\":[\"article\",\"version\"],"
    "\"additionalProperties\":false}";

const declare_tool knowhow_rows[KNOWHOW_TOOLS] = {
    {.name = "get_knowhow_status",
     .title = "Show the state of the know-how base",
     .description = "Shows how many facts from the rest of the server the know-how base has received so far: people, "
                    "calendar, staff roles, notification answers and stored texts. Read-only: it changes nothing and calls "
                    "no outside system.",
     .schema = knowhow_status_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "create_knowhow_article",
     .title = "Create a know-how article",
     .description = "Creates an article of the know-how base (how the venue does things) and gives it a number. Owners "
                    "only. Each version's text is also stored for its history. Immediate.",
     .schema = knowhow_create_schema},
    {.name = "update_knowhow_article",
     .title = "Update a know-how article",
     .description = "Makes a new version of an article from the fields given; the others stay. Owners only. Immediate.",
     .schema = knowhow_update_schema},
    {.name = "get_knowhow_article",
     .title = "Show a know-how article",
     .description = "Shows an article: title, version, tags, numbered steps and body, or an earlier version. Staff and "
                    "owners; owners-only articles are shown to owners only. Read-only.",
     .schema = knowhow_get_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_knowhow_articles",
     .title = "List know-how articles",
     .description = "Lists the articles you may read, oldest first: number | title | category | access | version | "
                    "changed, by category or tag. Read-only.",
     .schema = knowhow_list_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "search_knowhow",
     .title = "Search the know-how base",
     .description = "Finds a text in the articles you may read, titles first, then the articles with the most hits, "
                    "each with a short excerpt. Read-only.",
     .schema = knowhow_search_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_knowhow_history",
     .title = "Show an article's history",
     .description = "Lists the kept versions of an article, newest first, with who changed it, when, and whether its text "
                    "is stored. Read-only.",
     .schema = knowhow_history_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "restore_knowhow_version",
     .title = "Restore a know-how version",
     .description = "Makes a stored earlier version's text the new current version; nothing is deleted. Owners only. "
                    "Immediate.",
     .schema = knowhow_restore_schema},
};

const declare_table knowhow_table = {
    .tools = knowhow_rows,
    .tool_count = KNOWHOW_TOOLS,
};
