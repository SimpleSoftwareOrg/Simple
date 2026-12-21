#include "systems/posting/channels/chan_setup/chan_setup.h"

const declare_action chan_setup_action_rows[CHAN_SETUP_TOOL_COUNT] = {
    {.family = "posting", .name = "chan_setup_show", .tool = "posting_chan_setup_show",
     .summary = "Show channel switch, readiness, halt state and watch policy without secrets."},
    {.family = "posting", .name = "switch_set", .tool = "posting_switch_set",
     .summary = "Turn a channel's publish switch on (when ready and cut over) or off."},
    {.family = "posting", .name = "watch_set", .tool = "posting_watch_set",
     .summary = "Set the channel watch policy or a publication watch_until override."},
    {.family = "posting", .name = "status", .tool = "posting_status",
     .summary = "Show each channel's mode, switch, halt reason, last success and last failure."},
};

const declare_tool chan_setup_tool_rows[CHAN_SETUP_TOOL_COUNT] = {
    {.name = "posting_chan_setup_show", .title = "Show channel setup", .annotations = DECLARE_READ_ONLY,
     .description = "Shows channel readiness, switch state, halted flag and watch policy.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_switch_set", .title = "Set channel publish switch", .annotations = 0,
     .description = "Turns a channel publish switch ON (requires desc, API service 1-8, enabled, route, ids and "
                    "old_publisher_stopped=true) or OFF.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"enabled\":{\"type\":\"boolean\"},"
               "\"old_publisher_stopped\":{\"type\":\"boolean\"}},"
               "\"required\":[\"channel\",\"enabled\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_watch_set", .title = "Set watch policy or deadline", .annotations = 0,
     .description = "Sets watch policy (first_delay_s 60-86400, repeat_s 300-604800, watch_days 1-90) "
                    "and or a publication watch_until deadline (channel, 32-hex pub_id, until_utc > 0).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"first_delay_s\":{\"type\":\"integer\",\"minimum\":60,\"maximum\":86400},"
               "\"repeat_s\":{\"type\":\"integer\",\"minimum\":300,\"maximum\":604800},"
               "\"watch_days\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":90},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"until_utc\":{\"type\":\"integer\",\"minimum\":1}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_status", .title = "Show channel status", .annotations = DECLARE_READ_ONLY,
     .description = "Shows each channel's mode, switch, halt state and why, the time and far-side id of the last "
                    "success, and the time, class and reason of the last failure.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
};

const declare_table chan_setup_tool_table = {
    .tools = chan_setup_tool_rows,
    .families = NULL,
    .actions = chan_setup_action_rows,
    .tool_count = CHAN_SETUP_TOOL_COUNT,
    .family_count = 0u,
    .action_count = CHAN_SETUP_TOOL_COUNT,
};
