#include "systems/posting/editorial/posting_setup/posting_setup.h"

const declare_action posting_setup_action_rows[POSTING_SETUP_TOOL_COUNT] = {
    {.family = "posting", .name = "setup_show", .tool = "posting_setup_show",
     .summary = "Show editorial posting settings without raw addresses or far-side ids."},
    {.family = "posting", .name = "channel_set", .tool = "posting_channel_set",
     .summary = "Configure a posting channel's mode, enabled flag, language count and label."},
    {.family = "posting", .name = "channel_desc_set", .tool = "posting_channel_desc_set",
     .summary = "Declare a posting channel descriptor with limits, flags and languages."},
    {.family = "posting", .name = "route_set", .tool = "posting_route_set",
     .summary = "Configure an editorial draft routing entry for events to a channel."},
    {.family = "posting", .name = "route_ids_set", .tool = "posting_route_ids_set",
     .summary = "Set far-side destination ids for a channel or route slot."},
    {.family = "posting", .name = "image_base_set", .tool = "posting_image_base_set",
     .summary = "Set or clear the public HTTPS image base prefix."},
    {.family = "posting", .name = "limits_set", .tool = "posting_limits_set",
     .summary = "Set the missed-window limit and or planning window days."},
    {.family = "posting", .name = "editors_set", .tool = "posting_editors_set",
     .summary = "Grant or revoke reader or editor role for a person."},
    {.family = "posting", .name = "approvers_set", .tool = "posting_approvers_set",
     .summary = "Grant or revoke post approval right for a person."},
    {.family = "posting", .name = "rule_set", .tool = "posting_rule_set",
     .summary = "Set or remove timezone, cadence, quiet date, term or slot rules."},
    {.family = "", .name = "", .summary = "", .tool = ""},
    {.family = "", .name = "", .summary = "", .tool = ""},
};

const declare_tool posting_setup_tool_rows[POSTING_SETUP_TOOL_COUNT] = {
    {.name = "posting_setup_show", .title = "Show editorial setup", .annotations = DECLARE_READ_ONLY,
     .description = "Shows editorial settings by section; uses a blob reference when long.",
     .schema = "{\"type\":\"object\",\"properties\":{\"section\":{\"type\":\"string\","
               "\"enum\":[\"all\",\"channels\",\"routes\",\"rules\",\"limits\",\"access\"]}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_channel_set", .title = "Set a posting channel", .annotations = 0,
     .description = "Sets channel mode (1-3), enabled state, language count (1-4) and label (a-z0-9_-).",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"mode\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":3},\"enabled\":{\"type\":\"boolean\"},"
               "\"lang_count\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}},"
               "\"required\":[\"channel\",\"mode\",\"enabled\",\"lang_count\",\"name\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_channel_desc_set", .title = "Set a posting channel descriptor", .annotations = 0,
     .description = "Sets a channel descriptor with limits, capability flags, image rules and ISO languages.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"mode\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":3},"
               "\"outcome_class\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4},"
               "\"service\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8},\"enabled\":{\"type\":\"boolean\"},"
               "\"image_rule\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":3},"
               "\"image_min\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":16},"
               "\"image_max\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":16},"
               "\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255},"
               "\"media_formats\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":15},"
               "\"text_max_chars\":{\"type\":\"integer\",\"minimum\":0},"
               "\"caption_max_chars\":{\"type\":\"integer\",\"minimum\":0},"
               "\"image_max_bytes\":{\"type\":\"integer\",\"minimum\":0},"
               "\"sched_min_s\":{\"type\":\"integer\",\"minimum\":0},\"sched_max_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"rate_per_day\":{\"type\":\"integer\",\"minimum\":0},\"rate_per_hour\":{\"type\":\"integer\",\"minimum\":0},"
               "\"min_gap_s\":{\"type\":\"integer\",\"minimum\":0},\"title_max_chars\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"hashtag_max\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"image_min_width\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"image_min_height\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"aspect_min_x1000\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"aspect_max_x1000\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"aspect_pref_x1000\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"langs\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":4,\"items\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2}},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}},"
               "\"required\":[\"channel\",\"mode\",\"outcome_class\",\"service\",\"enabled\",\"langs\",\"name\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_route_set", .title = "Set a posting route", .annotations = 0,
     .description = "Sets a routing slot (1-64) linking events to a channel and lowercase language.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"brand\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8},"
               "\"kind_mask\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":15},"
               "\"enabled\":{\"type\":\"boolean\"},\"lang\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2},"
               "\"lead_s\":{\"type\":\"integer\",\"minimum\":0},\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":7}},"
               "\"required\":[\"route_id\",\"channel\",\"brand\",\"kind_mask\",\"enabled\",\"lang\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_route_ids_set", .title = "Set far-side route ids", .annotations = 0,
     .description = "Sets up to 4 non-secret far-side destination ids for a channel or route slot.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"items\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"kind\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8},"
               "\"value\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64}},"
               "\"required\":[\"kind\",\"value\"],\"additionalProperties\":false}}},"
               "\"required\":[\"route_id\",\"channel\",\"items\"],\"additionalProperties\":false}"},
    {.name = "posting_image_base_set", .title = "Set public HTTPS image base", .annotations = 0,
     .description = "Sets a public https:// image base prefix (9-256 bytes) or clears it with an empty string.",
     .schema = "{\"type\":\"object\",\"properties\":{\"base_url\":{\"type\":\"string\",\"maxLength\":256}},"
               "\"required\":[\"base_url\"],\"additionalProperties\":false}"},
    {.name = "posting_limits_set", .title = "Set editorial limits", .annotations = 0,
     .description = "Sets missed_limit_s (60-604800) and or planning_window_days (1-365).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"missed_limit_s\":{\"type\":\"integer\",\"minimum\":60,\"maximum\":604800},"
               "\"planning_window_days\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":365}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_editors_set", .title = "Set editorial role", .annotations = 0,
     .description = "Sets a person's editorial role (0 none, 1 reader, 2 editor).",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"role\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2}},"
               "\"required\":[\"person\",\"role\"],\"additionalProperties\":false}"},
    {.name = "posting_approvers_set", .title = "Set post approver right", .annotations = 0,
     .description = "Enables or disables a person's right to approve posting drafts.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"person\",\"enabled\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_rule_set", .title = "Set or remove editorial rules", .annotations = 0,
     .description = "Sets zone, cadence, quiet date, restricted term or slot rules.",
     .schema = "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\","
               "\"enum\":[\"zone\",\"cadence\",\"quiet_date_add\",\"quiet_date_remove\","
               "\"term_add\",\"term_remove\",\"slot_set\",\"slot_remove\"]},"
               "\"std_offset_s\":{\"type\":\"integer\",\"minimum\":-64800,\"maximum\":64800},"
               "\"dst_offset_s\":{\"type\":\"integer\",\"minimum\":-64800,\"maximum\":64800},"
               "\"dst_start_month\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":12},"
               "\"dst_start_hour_utc\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},"
               "\"dst_end_month\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":12},"
               "\"dst_end_hour_utc\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"lead_s\":{\"type\":\"integer\",\"minimum\":0},\"min_gap_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"max_per_day\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"pref_hour\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},"
               "\"pref_minute\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":59},"
               "\"quiet_weekdays\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":127},"
               "\"forbid_prices\":{\"type\":\"boolean\"},"
               "\"order_rank\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":16},"
               "\"local_day\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":84005},"
               "\"term\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64},"
               "\"event_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"kind\"],\"additionalProperties\":false}"},
    {.name = "", .title = "", .description = "", .schema = ""},
    {.name = "", .title = "", .description = "", .schema = ""},
};
