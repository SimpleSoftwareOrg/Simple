#include <stddef.h>

#include "systems/screens/book/catalog/screens_catalog.h"

static const char screens_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\",\"enum\":[\"block\",\"page\"],\"description\":\"Only blocks "
    "or only pages; both when left out.\"}},\"additionalProperties\":false}";

static const char screens_show_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\",\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":"
    "\"string\",\"description\":\"The name from list, such as month.\"},\"number\":{\"type\":\"integer\",\"minimum\":1,"
    "\"description\":\"A try or an earlier version by its number, instead of kind and name.\"},\"built_in\":{\"type\":\"boolean\","
    "\"default\":false,\"description\":\"The one in the program, also when a stored one stands.\"},\"from\":{\"type\":\"integer\","
    "\"minimum\":0,\"description\":\"Only for a document over 30000 bytes: the number the part before gave.\"}},"
    "\"additionalProperties\":false}";

static const char screens_guide_schema[] =
    "{\"type\":\"object\",\"properties\":{\"about\":{\"type\":\"string\",\"enum\":[\"start\",\"document\",\"reads\",\"actions\"],"
    "\"default\":\"start\",\"description\":\"start: how it works and the shape of a block and a page. document: the parts a block is "
    "drawn with. reads: every read with its facts. actions: what a button can do.\"},\"read\":{\"type\":\"string\",\"description\":"
    "\"One read, such as calendar.upcoming, with every fact and argument it has.\"}},\"additionalProperties\":false}";

static const char screens_try_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\",\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":"
    "\"string\",\"description\":\"Small letters, digits and _. A name that exists changes that one, another name makes a new "
    "one.\"},\"document\":{\"type\":[\"object\",\"string\"],\"description\":\"The whole document, as show gives it: a JSON object, "
    "or its text. At most 32768 bytes.\"},\"made_from\":{\"type\":\"integer\",\"minimum\":0,\"description\":\"The number show gave "
    "for the text you changed; 0 for the one in the program.\"},\"reason\":{\"type\":\"string\",\"description\":\"What changes and "
    "why, in one sentence of at most 200 bytes. It stays in the history.\"}},\"required\":[\"kind\",\"name\",\"document\","
    "\"reason\"],\"additionalProperties\":false}";

static const char screens_keep_schema[] =
    "{\"type\":\"object\",\"properties\":{\"number\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The number of the "
    "try.\"},\"reason\":{\"type\":\"string\",\"description\":\"Why, when the sentence given with the try is not enough. At most 200 "
    "bytes.\"},\"confirm\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Without it only shows what would change. true "
    "does it.\"},\"seen\":{\"type\":\"integer\",\"minimum\":0,\"description\":\"With confirm: the number that stood in the look "
    "before.\"}},\"required\":[\"number\"],\"additionalProperties\":false}";

static const char screens_undo_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\",\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":"
    "\"string\"},\"number\":{\"type\":\"integer\",\"minimum\":0,\"description\":\"Go back to this number from history; 0 is the one "
    "in the program. Left out: one step back.\"},\"reason\":{\"type\":\"string\",\"description\":\"At most 200 bytes.\"},\"seen\":"
    "{\"type\":\"integer\",\"minimum\":0,\"description\":\"Only when this number still stands.\"}},\"required\":[\"kind\","
    "\"name\"],\"additionalProperties\":false}";

static const char screens_history_schema[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\",\"enum\":[\"block\",\"page\"]},\"name\":{\"type\":"
    "\"string\"}},\"required\":[\"kind\",\"name\"],\"additionalProperties\":false}";

static const char screens_drop_schema[] =
    "{\"type\":\"object\",\"properties\":{\"number\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The number of a try, or of an "
    "earlier version that does not stand.\"}"
    "},\"required\":[\"number\"],\"additionalProperties\":false}";

const declare_tool screens_rows[SCREENS_TOOLS] = {
    {.name = "list_screens",
     .title = "List the pages and blocks of the screens",
     .description = "Lists the pages and blocks of the web screens with the number that stands, whether it is the one in the program or a "
                    "kept one, who kept it and why, and the tries that wait. Owners only. Read-only.",
     .schema = screens_list_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "show_screen",
     .title = "Show a page or block as its document",
     .description = "Shows the JSON document of a page or block with its number, also of the ones in the program. Change that text and "
                    "give it to try. Owners only. Read-only.",
     .schema = screens_show_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_screens_guide",
     .title = "How to write a page or block",
     .description = "Says how a page and a block are written: their shape, every read with its facts and arguments, what a button can "
                    "do, and a working example. Read this first. Owners only. Read-only.",
     .schema = screens_guide_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "try_screen",
     .title = "Try a page or block",
     .description = "Checks a document and, when it fits, stores it as a try. Answers with the address where the "
                    "owners can look at it, or with every fault and its place. Nothing changes for anybody else. Owners only.",
     .schema = screens_try_schema},
    {.name = "keep_screen",
     .title = "Keep a try for everybody",
     .description = "Puts a try in the place of what stands, for everybody and at once, without a deploy. Without confirm it shows what "
                    "would change. A new page is kept only by an owner's own press on the page of the try. Owners only.",
     .schema = screens_keep_schema},
    {.name = "undo_screen",
     .title = "Go back to an earlier page or block",
     .description = "Goes one step back at once, or to a number of the history, or to the one in the program. Nothing is lost: the "
                    "answer names the way forward again. Owners only.",
     .schema = screens_undo_schema},
    {.name = "get_screen_history",
     .title = "Show the history of a page or block",
     .description = "Shows the last changes of a page or block, newest first: number, when, who, by hand or by Claude, and why. Owners "
                    "only. Read-only.",
     .schema = screens_history_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "drop_screen_try",
     .title = "Throw a try or an earlier version away",
     .description = "Throws a try away that was not kept, or an earlier version nobody will go back to, when the store is full. "
                    "What stands does not change. Owners only.",
     .schema = screens_drop_schema},
};

const declare_table screens_table = {.tools = screens_rows, .tool_count = SCREENS_TOOLS};
