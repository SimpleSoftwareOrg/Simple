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
    "the offset of its next part.\"},\"piece\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4095,\"description\":\"Start at "
    "this step, heading or paragraph, counted from 0; instead of offset.\"}},\"required\":[\"article\"],\"additionalProperties\":false}";

static const char knowhow_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255},\"tag\":{\"type\":"
    "\"string\",\"description\":\"Only articles with this tag, ignoring the case of A to Z.\"},\"stale\":{\"type\":\"boolean\","
    "\"default\":false,\"description\":\"Only the articles not checked for 180 days or more.\"},\"archived\":{\"type\":"
    "\"boolean\",\"default\":false,\"description\":\"The archived articles instead of the ones in use.\"},\"to_read\":{\"type\":"
    "\"boolean\",\"default\":false,\"description\":\"Only required reading you have not marked read.\"},\"newest\":{\"type\":"
    "\"boolean\",\"default\":false,\"description\":\"Newest change first instead of oldest article first.\"},\"offset\":{\"type\":"
    "\"integer\",\"minimum\":0,\"default\":0}},\"additionalProperties\":false}";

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

static const char knowhow_link_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article that links.\"},"
    "\"target\":{\"type\":\"integer\",\"description\":\"The article it links to.\"},\"linked\":{\"type\":\"boolean\","
    "\"default\":true,\"description\":\"false removes the link.\"}},\"required\":[\"article\",\"target\"],"
    "\"additionalProperties\":false}";

static const char knowhow_check_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"}},"
    "\"required\":[\"article\"],\"additionalProperties\":false}";

static const char knowhow_archive_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"},"
    "\"archived\":{\"type\":\"boolean\",\"default\":true,\"description\":\"false brings the article back into use.\"}},"
    "\"required\":[\"article\"],\"additionalProperties\":false}";

static const char knowhow_require_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"},"
    "\"everyone\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Everyone in the people list must read it.\"},"
    "\"people\":{\"type\":\"array\",\"maxItems\":16,\"items\":{\"type\":\"integer\",\"minimum\":1},\"description\":"
    "\"The person numbers from the people list who must read it.\"},"
    "\"roles\":{\"type\":\"array\",\"maxItems\":2,\"items\":{\"type\":\"string\",\"enum\":[\"bar\",\"door\"]},"
    "\"description\":\"The staff roles that must read it; roles are set with labour set_role.\"},\"positions\":{\"type\":\"array\",\"maxItems\":32,\"items\":"
    "{\"type\":\"integer\",\"minimum\":1,\"maximum\":32},\"description\":\"The staff positions that must read it.\"}},"
    "\"required\":[\"article\"],\"additionalProperties\":false}";

static const char knowhow_read_schema[] =
    "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"},"
    "\"version\":{\"type\":\"integer\",\"description\":\"The version you read; refused when it is no longer the current "
    "one.\"}},\"required\":[\"article\"],\"additionalProperties\":false}";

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
     .description = "Creates an article of the know-how base (how the venue does things) and gives it a number. Staff and "
                    "owners; an owners-only article needs an owner. Each version's text is also stored for its history. "
                    "Immediate.",
     .schema = knowhow_create_schema},
    {.name = "update_knowhow_article",
     .title = "Update a know-how article",
     .description = "Makes a new version of an article from the fields given; the others stay. Owners only. Immediate.",
     .schema = knowhow_update_schema},
    {.name = "get_knowhow_article",
     .title = "Show a know-how article",
     .description = "Shows an article: title, version, tags, numbered steps and body, or an earlier version, with its last "
                    "check, required reading, read marks and links. Staff and owners; owners-only articles are shown to owners "
                    "only. Read-only.",
     .schema = knowhow_get_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_knowhow_articles",
     .title = "List know-how articles",
     .description = "Lists the articles you may read, oldest first, or newest change first when asked: number | title | "
                    "category | access | version | changed, flagged stale (not checked for 180 days), archived or required "
                    "reading; by category, tag, staleness or what you still must read. Archived articles are listed only "
                    "when asked for. Read-only.",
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
    {.name = "link_knowhow_articles",
     .title = "Link know-how articles",
     .description = "Links one article to another (at most 16 links each), or removes the link. Owners only. Immediate.",
     .schema = knowhow_link_schema},
    {.name = "check_knowhow_article",
     .title = "Mark a know-how article checked",
     .description = "Records that an owner checked the current version today. An article not checked for 180 days is "
                    "stale. Owners only. Immediate.",
     .schema = knowhow_check_schema},
    {.name = "archive_knowhow_article",
     .title = "Archive a know-how article",
     .description = "Archives an article, so list and search leave it out, or brings it back. Nothing is deleted. Owners "
                    "only. Immediate.",
     .schema = knowhow_archive_schema},
    {.name = "require_knowhow_reading",
     .title = "Set an article's required reading",
     .description = "Sets who must read an article: everyone, named people from the people list, staff roles (bar, door) "
                    "or staff positions; what is left out is cleared. Works with no roles set; roles are set with labour "
                    "set_role. Owners only. Immediate.",
     .schema = knowhow_require_schema},
    {.name = "mark_knowhow_read",
     .title = "Mark a know-how article read",
     .description = "Records that you read the current version of an article. Staff and owners. Immediate.",
     .schema = knowhow_read_schema},
};

const declare_table knowhow_table = {
    .tools = knowhow_rows,
    .tool_count = KNOWHOW_TOOLS,
};
