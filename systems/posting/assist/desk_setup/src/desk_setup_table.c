#include "systems/posting/assist/desk_setup/desk_setup.h"

const declare_action desk_setup_action_rows[DESK_SETUP_TOOL_COUNT] = {
    {.family = "posting", .name = "desk_setup_show", .tool = "posting_desk_setup_show",
     .summary = "Show desk callers, site ids, lease length and playbooks without secrets."},
    {.family = "posting", .name = "desk_caller_set", .tool = "posting_desk_caller_set",
     .summary = "Allow or revoke a desk caller person id (max 16 active)."},
    {.family = "posting", .name = "desk_site_set", .tool = "posting_desk_site_set",
     .summary = "Set a desk site id and flags for a channel."},
    {.family = "posting", .name = "desk_lease_set", .tool = "posting_desk_lease_set",
     .summary = "Set the desk job lease length in minutes (1 to 120)."},
    {.family = "posting", .name = "playbook_set", .tool = "posting_playbook_set",
     .summary = "Bind a channel to a named playbook and its SHA-256 hash."},
};

const declare_tool desk_setup_tool_rows[DESK_SETUP_TOOL_COUNT] = {
    {.name = "posting_desk_setup_show", .title = "Show desk setup", .annotations = DECLARE_READ_ONLY,
     .description = "Shows desk callers, lease minutes, site ids and configured playbooks.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_desk_caller_set", .title = "Set desk caller", .annotations = 0,
     .description = "Enables or disables a desk caller id (person >= 1, max 16 active).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},"
               "\"required\":[\"person\",\"enabled\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_desk_site_set", .title = "Set desk site mapping", .annotations = 0,
     .description = "Sets channel (1-16), site_id (1-65535) and flags (0-3) for desk publishing.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"site_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535},"
               "\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":3}},"
               "\"required\":[\"channel\",\"site_id\",\"flags\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_desk_lease_set", .title = "Set desk lease minutes", .annotations = 0,
     .description = "Sets the desk worker job lease length between 1 and 120 minutes.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"lease_minutes\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":120}},"
               "\"required\":[\"lease_minutes\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_playbook_set", .title = "Set channel playbook", .annotations = 0,
     .description = "Sets a channel's playbook name ([a-z][a-z0-9_]*, 1-32 bytes) and non-zero 64-hex SHA-256 hash.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"playbook_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},"
               "\"required\":[\"channel\",\"name\",\"playbook_hash\"],"
               "\"additionalProperties\":false}"},
};
