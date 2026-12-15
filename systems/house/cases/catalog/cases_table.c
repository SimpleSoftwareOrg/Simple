#include <stddef.h>

#include "systems/house/cases/catalog/cases_catalog.h"

static const char cases_open_schema[] =
    "{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\",\"description\":\"1 to 160 bytes, no control "
    "characters.\"},\"description\":{\"type\":\"string\",\"description\":\"What happened, at most 16000 bytes; new line and tab "
    "are its only control characters. Name people by alias, never by real name.\"},\"place\":{\"type\":\"string\",\"enum\":"
    "[\"inside\",\"outside\"]},\"night\":{\"type\":\"string\",\"description\":\"The night it happened, YYYY-MM-DD.\"},"
    "\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"investigating\",\"decided\",\"closed\"],\"default\":\"open\"},"
    "\"assignee\":{\"type\":\"integer\",\"description\":\"The directory person who follows the case up.\"},\"reason\":{\"type\":"
    "\"string\",\"enum\":[\"legal evidence\",\"stated\"],\"default\":\"legal evidence\",\"description\":\"Why the case is "
    "kept; stated means the description says why.\"}},\"required\":[\"title\",\"place\"],\"additionalProperties\":false}";

static const char cases_get_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"}},"
    "\"required\":[\"case\"],\"additionalProperties\":false}";

static const char cases_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0}},"
    "\"additionalProperties\":false}";

static const char cases_grant_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"person\":"
    "{\"type\":\"integer\",\"description\":\"The directory person who gets access.\"},\"level\":{\"type\":\"string\",\"enum\":"
    "[\"view\",\"contribute\"],\"default\":\"view\",\"description\":\"view reads the case; contribute also adds entries and "
    "actions.\"},\"until\":{\"type\":\"string\",\"description\":\"The last day of access, YYYY-MM-DD; no end when left out.\"}},"
    "\"required\":[\"case\",\"person\"],\"additionalProperties\":false}";

static const char cases_status_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char cases_revoke_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"person\":"
    "{\"type\":\"integer\",\"description\":\"The directory person whose access ends.\"}},\"required\":[\"case\",\"person\"],"
    "\"additionalProperties\":false}";

const declare_tool cases_rows[CASES_TOOLS] = {
    {.name = "open_case",
     .title = "Open an incident case",
     .description = "Opens an incident case file with a title, a description and the place, and gives it a random number and "
                    "a yearly YYYY-nnn number. Owners only. Cases are kept indefinitely as legal evidence; name people by "
                    "alias, never by real name. Every call is recorded in the case audit. Immediate.",
     .schema = cases_open_schema},
    {.name = "get_case",
     .title = "Show an incident case",
     .description = "Shows a case: title, status, place, night, who opened it and the description; owners also see the yearly "
                    "number and who has access. Owners and the people the case is granted to. Every view is recorded in the "
                    "case audit; it changes nothing else.",
     .schema = cases_get_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_cases",
     .title = "List incident cases",
     .description = "Lists the cases you may see, newest first: number | title | status | place | night. Owners see every "
                    "case, others the cases granted to them. Every list is recorded in the case audit; it changes nothing else.",
     .schema = cases_list_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "grant_case_access",
     .title = "Grant access to a case",
     .description = "Lets a directory person view a case, or also contribute to it, until an optional last day; at most 16 "
                    "people a case. Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_grant_schema},
    {.name = "revoke_case_access",
     .title = "Revoke access to a case",
     .description = "Ends a person's access to a case from their next call. Owners only. Recorded in the case audit. Immediate.",
     .schema = cases_revoke_schema},
    {.name = "get_cases_status",
     .title = "Show the state of the case files",
     .description = "Shows how full the case files are: owners see the cases, grants and text bytes against their limits, "
                    "with a warning from 80% full; when a table is full, new entries are refused and the old ones stay. "
                    "Others see how many cases they may see. Recorded in the case audit; it changes nothing else.",
     .schema = cases_status_schema,
     .annotations = DECLARE_READ_ONLY},
};

const declare_table cases_table = {
    .tools = cases_rows,
    .tool_count = CASES_TOOLS,
};
