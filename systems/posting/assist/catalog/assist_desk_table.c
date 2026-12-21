#include "systems/posting/assist/catalog/assist_catalog.h"

const declare_action assist_desk_action_rows[ASSIST_DESK_ACTIONS] = {
    {.family = "posting", .name = "desk_claim", .tool = "posting_desk_claim",
     .summary = "Claim the next due desk job, or return the job currently held by this desk."},
    {.family = "posting", .name = "desk_report", .tool = "posting_desk_report",
     .summary = "Report the outcome and evidence hashes of the leased desk job."},
    {.family = "posting", .name = "desk_renew", .tool = "posting_desk_renew",
     .summary = "Extend the lease deadline of the desk job currently held by this desk."},
};

const declare_tool assist_desk_tool_rows[ASSIST_DESK_TOOLS] = {
    {.name = "posting_desk_claim", .title = "Claim the next desk job", .annotations = 0,
     .description = "Claims the next due desk job for the authorized desk identity, returning content by reference.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}"},
    {.name = "posting_desk_report", .title = "Report a desk job result", .annotations = 0,
     .description = "Reports live, failed, unknown or stopped with lease_seq and SHA-256 evidence hashes.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1},"
               "\"result\":{\"type\":\"string\",\"enum\":[\"live\",\"failed\",\"unknown\",\"stopped\"]},"
               "\"reason\":{\"type\":\"string\",\"maxLength\":64},"
               "\"stop_reason\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":11},"
               "\"submitted\":{\"type\":\"boolean\"},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512},"
               "\"evidence_hashes\":{\"type\":\"array\",\"maxItems\":8,"
               "\"items\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}}},"
               "\"required\":[\"job_id\",\"pub_id\",\"lease_seq\",\"result\",\"stop_reason\",\"submitted\","
               "\"evidence_hashes\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_renew", .title = "Renew a desk job lease", .annotations = 0,
     .description = "Extends the lease of the job held by the authorized desk identity.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1}},"
               "\"required\":[\"job_id\",\"lease_seq\"],\"additionalProperties\":false}"},
};

const declare_table assist_desk_tool_table = {
    .tools = assist_desk_tool_rows, .families = NULL, .actions = assist_desk_action_rows,
    .tool_count = ASSIST_DESK_TOOLS, .family_count = ASSIST_DESK_FAMILIES, .action_count = ASSIST_DESK_ACTIONS,
};

const declare_table assist_desk_tools_table = {
    .tools = assist_desk_tool_rows,
    .tool_count = ASSIST_DESK_TOOLS,
};
