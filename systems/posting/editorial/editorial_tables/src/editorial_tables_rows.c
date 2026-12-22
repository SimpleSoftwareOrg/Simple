#include "systems/posting/editorial/editorial_tables/editorial_tables.h"

#include "systems/posting/editorial/catalog/editorial_catalog.h"

const declare_family posting_family_rows[POSTING_FAMILIES] = {
    {.name = "posting", .title = "Posting", .order = 0,
     .summary = "Review, edit, approve, schedule, reject, withdraw and track venue event posts."},
};

const declare_action posting_action_rows[POSTING_ACTIONS] = {
    {.family = "posting", .name = "waiting", .tool = "posting_waiting",
     .summary = "List posts and publications waiting for a person, oldest first."},
    {.family = "posting", .name = "show", .tool = "posting_show",
     .summary = "Show one post's metadata, text blob reference, hash, cuts and publications."},
    {.family = "posting", .name = "edit", .tool = "posting_edit",
     .summary = "Create a new post revision from inline text or an uploaded text blob."},
    {.family = "posting", .name = "approve", .tool = "posting_approve",
     .summary = "Approve one draft post matching the content hash the caller saw."},
    {.family = "posting", .name = "approve_period", .tool = "posting_approve_period",
     .summary = "Approve listed draft posts in a UTC period whose hashes still match."},
    {.family = "posting", .name = "reject", .tool = "posting_reject",
     .summary = "Reject a draft post with an optional reason code and short note."},
    {.family = "posting", .name = "withdraw", .tool = "posting_withdraw",
     .summary = "Withdraw a post before publication with an optional reason code and note."},
    {.family = "posting", .name = "schedule", .tool = "posting_schedule",
     .summary = "Schedule or reschedule an approved post at a UTC timestamp."},
    {.family = "posting", .name = "where", .tool = "posting_where",
     .summary = "Show every channel, publication state and live address for an event."},
};

const declare_tool posting_tool_rows[POSTING_TOOLS] = {
    {.name = "posting_waiting", .title = "List posting items waiting for a person", .annotations = DECLARE_READ_ONLY,
     .description = "Lists draft and stale posts plus failed, unknown and waiting publications oldest first, with resolving actions.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_show", .title = "Show one post", .annotations = DECLARE_READ_ONLY,
     .description = "Shows one post's metadata, content hash, text by blob reference, images, cuts and publications.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_edit", .title = "Edit a post revision, text inline or as a blob", .annotations = 0,
     .description = "Creates the next post revision from text given inline or as an uploaded blob reference (at most 8192 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"text\":{\"type\":\"string\",\"maxLength\":8192},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192}},\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false},"
               "\"images\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_approve", .title = "Approve a draft post", .annotations = 0,
     .description = "Approves one draft post if the caller holds the approver right and the content hash matches.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_approve_period", .title = "Approve listed posts in a period", .annotations = 0,
     .description = "Approves up to 64 listed (post_id, content_hash) pairs whose events start inside [from_utc, to_utc].",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_utc\":{\"type\":\"integer\"},\"to_utc\":{\"type\":\"integer\"},"
               "\"items\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}}},\"required\":[\"from_utc\",\"to_utc\",\"items\"],\"additionalProperties\":false}"},
    {.name = "posting_reject", .title = "Reject a draft post", .annotations = 0,
     .description = "Rejects a draft post with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_withdraw", .title = "Withdraw a post", .annotations = DECLARE_DESTRUCTIVE,
     .description = "Withdraws a post before publication with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_schedule", .title = "Schedule or reschedule an approved post", .annotations = 0,
     .description = "Schedules an approved post or reschedules a scheduled post at due_utc (UTC seconds).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"post_id\",\"due_utc\"],\"additionalProperties\":false}"},
    {.name = "posting_where", .title = "Show where an event is live", .annotations = DECLARE_READ_ONLY,
     .description = "Lists every channel, post state, publication state and live address for one event id.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"event_id\"],\"additionalProperties\":false}"},
};

const declare_table posting_tool_table = {
    .tools = posting_tool_rows, .families = posting_family_rows, .actions = posting_action_rows,
    .tool_count = POSTING_TOOLS, .family_count = POSTING_FAMILIES, .action_count = POSTING_ACTIONS,
};

const declare_table posting_tools_table = {
    .tools = posting_tool_rows,
    .tool_count = POSTING_TOOLS,
};
