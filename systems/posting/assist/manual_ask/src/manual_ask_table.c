#include "systems/posting/assist/manual_ask/manual_ask.h"

const declare_action manual_ask_action_rows[MANUAL_ASK_TOOL_COUNT] = {
    {.family = "posting", .name = "manual_list", .tool = "posting_manual_list",
     .summary = "List waiting manual posting packs oldest first without post text."},
    {.family = "posting", .name = "manual_pack", .tool = "posting_manual_pack",
     .summary = "Show one manual pack with text by blob reference, images, checklist and due time."},
    {.family = "posting", .name = "manual_posted", .tool = "posting_manual_posted",
     .summary = "Record the live HTTPS address of a manually posted publication."},
    {.family = "posting", .name = "manual_skip", .tool = "posting_manual_skip",
     .summary = "Close a waiting manual pack without posting, with a reason code."},
};

const declare_tool manual_ask_tool_rows[MANUAL_ASK_TOOL_COUNT] = {
    {.name = "posting_manual_list", .title = "List waiting manual packs", .annotations = DECLARE_READ_ONLY,
     .description = "Lists waiting manual posting packs oldest first (at most 16 per page, no text).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_manual_pack", .title = "Show one manual pack", .annotations = DECLARE_READ_ONLY,
     .description = "Returns one manual pack with approved text by blob reference, images, checklist and site name.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32}},"
               "\"required\":[\"pub_id\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_posted", .title = "Record manual post link", .annotations = 0,
     .description = "Records the live HTTPS address for a waiting manual pack; repeating the same link changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512},"
               "\"checklist_checked\":{\"type\":\"boolean\"}},"
               "\"required\":[\"pub_id\",\"url\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_skip", .title = "Skip a manual pack", .annotations = 0,
     .description = "Closes a waiting manual pack without posting using reason code 1 to 5.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"close_reason\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":5}},"
               "\"required\":[\"pub_id\",\"close_reason\"],\"additionalProperties\":false}"},
};
