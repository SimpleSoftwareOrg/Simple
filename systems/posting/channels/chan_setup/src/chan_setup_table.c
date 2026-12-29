#include "systems/posting/channels/chan_setup/chan_setup.h"

const declare_tool chan_setup_tool_rows[CHAN_SETUP_TOOL_ROWS] = {
    {.name = "posting_chan_setup_show", .title = "Show channel setup", .annotations = DECLARE_READ_ONLY,
     .digest = "\xce\x25\x52\x9d\x9c\xf8\x77\x37\x59\xd8\x91\xf7\x8d\xc3\x01\xd1\x80\xd1\xc9\x59\x8a\x6a\xfb\xba\x63\x92\x0b\x7b\x08\xe2\x01\xe7",
     .description = "Shows channel readiness, switch state, halted flag and watch policy.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}}}"},
    {.name = "posting_switch_set", .title = "Set channel publish switch", .annotations = 0,
     .digest = "\xc1\x66\xd0\xb0\x2f\xee\xcd\x83\x90\x31\xe4\x67\x5a\xf6\xe9\xd6\x90\xe9\x1b\xcd\x05\x05\x59\x35\x6f\x5b\xe6\x6f\xa3\x71\xaa\x94",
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
               "\"required\":[\"channel\",\"enabled\"]}"},
    {.name = "posting_watch_set", .title = "Set watch policy or deadline", .annotations = 0,
     .digest = "\x62\x9a\xc4\x62\xad\xbd\x71\xad\x7f\x48\xec\xa8\xd7\xc6\xd1\x6f\xb5\x32\xfb\xe7\x0d\xe2\x8f\xac\x69\x38\x32\xf3\x83\x64\xe5\x2f",
     .description = "Sets watch policy (first_delay_s 60-86400, repeat_s 300-604800, watch_days 1-90) "
                    "and or a publication watch_until deadline (channel, 32-hex pub_id, until_utc > 0).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"first_delay_s\":{\"type\":\"integer\",\"minimum\":60,\"maximum\":86400},"
               "\"repeat_s\":{\"type\":\"integer\",\"minimum\":300,\"maximum\":604800},"
               "\"watch_days\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":90},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"until_utc\":{\"type\":\"integer\",\"minimum\":1}}}"},
    {.name = "posting_status", .title = "Show channel status", .annotations = DECLARE_READ_ONLY,
     .digest = "\xff\xcd\x08\x4e\x98\x2a\xaf\x2f\xbe\xf4\x12\x4f\x53\xf2\x70\xe0\x84\x9c\xf7\x8b\x8c\x46\x68\x84\x9e\x01\xa9\xeb\x90\x25\x9d\x0a",
     .description = "Shows each channel's mode, switch, halt state and why, the time and far-side id of the last "
                    "success, and the time, class and reason of the last failure.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}}}"},
    {.name = "posting_keys", .title = "Show posting keys", .annotations = DECLARE_READ_ONLY,
     .digest = "\x59\xea\x5c\x80\x19\x3c\xe5\x3b\xae\xb1\xd7\xeb\x51\x5a\xf0\x6a\xa0\xf9\x55\x7b\xf3\xb1\x5b\x64\x3a\x65\x2a\xea\xc6\x50\x33\xfa",
     .description = "Owners only. Shows for each outside-service key whether it is set, who changed it and when, and "
                    "the address of the page where keys are entered; never a value. Open this address only. Never "
                    "write a key in the chat: a key written in the chat must be replaced at the provider.",
     .schema = "{\"type\":\"object\",\"properties\":{}}"},
};

const declare_table chan_setup_tool_table = {
    .tools = chan_setup_tool_rows,
    .tool_count = CHAN_SETUP_TOOL_ROWS,
};
