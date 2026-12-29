#include "systems/posting/channels/chan_setup/chan_setup.h"

const declare_tool chan_setup_tool_rows[CHAN_SETUP_TOOL_ROWS] = {
    {.name = "posting_chan_setup_show", .title = "Show channel setup", .annotations = DECLARE_READ_ONLY,
     .digest = "\xd7\x6b\x8d\xb3\xbd\x01\x7d\x46\x2c\x6c\xe3\x03\xe1\xcc\x29\xec\xf8\x81\x19\x98\x14\xf6\x84\x05\xc3\x9e\x4c\x21\x2e\xc3\xe4\xec",
     .description = "Shows channel readiness, switch state, halted flag and watch policy.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_switch_set", .title = "Set channel publish switch", .annotations = 0,
     .digest = "\x32\xa8\x31\xb7\xdd\x38\x35\x9c\x74\x94\x49\xe0\xc6\x8e\x61\x6a\x41\xbf\x1a\x32\xa7\x42\x98\x16\x87\xe7\xf0\xee\x77\x9d\xeb\x02",
     .description = "Turns a channel publish switch ON (requires desc, API service 1-8, enabled, route, ids and "
                    "old_publisher_stopped=true) or OFF. ON first answers with the list of what then goes out by itself "
                    "and a code: show the list to the person who asked, and call again with leaves=code only after their "
                    "yes. from shows the next page of a long list.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"enabled\":{\"type\":\"boolean\"},"
               "\"old_publisher_stopped\":{\"type\":\"boolean\"},"
               "\"leaves\":{\"type\":\"string\",\"maxLength\":16},"
               "\"from\":{\"type\":\"integer\",\"minimum\":1}},"
               "\"required\":[\"channel\",\"enabled\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_watch_set", .title = "Set watch policy or deadline", .annotations = 0,
     .digest = "\xf8\x7c\x05\x56\xd4\x3e\x1c\x62\x73\x29\xfe\xc1\x54\xce\x82\xf8\xb7\xc6\xaf\x53\xf5\xd3\x45\x3d\x23\x35\x4f\x5b\x79\xfc\xeb\x0c",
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
     .digest = "\xda\x8d\xb6\xb6\x43\x12\x57\x9c\x9c\x16\x0f\xa7\x6d\x58\x99\x40\xe9\x97\xde\x1e\x02\x4b\x90\x06\x8d\x64\xb1\x14\xc1\xf2\xf1\x99",
     .description = "Shows each channel's mode, switch, halt state and why, the time and far-side id of the last "
                    "success, and the time, class and reason of the last failure.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_keys", .title = "Show posting keys", .annotations = DECLARE_READ_ONLY,
     .digest = "\xca\xac\xde\x18\x6d\xdf\x64\x20\x05\xc3\x1d\xa2\xa8\x71\x05\xce\x56\x51\x63\xab\x15\x93\xf2\xb7\x1f\xda\xae\x4c\xd6\x8a\x81\x84",
     .description = "Owners only. Shows for each outside-service key whether it is set, who changed it and when, and "
                    "the address of the page where keys are entered; never a value. Open this address only. Never "
                    "write a key in the chat: a key written in the chat must be replaced at the provider.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}"},
};

const declare_table chan_setup_tool_table = {
    .tools = chan_setup_tool_rows,
    .tool_count = CHAN_SETUP_TOOL_ROWS,
};
