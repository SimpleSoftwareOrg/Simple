#include "systems/posting/system/src/posting_system_tables.h"

const declare_tool posting_system_ed_tools[POSTING_EDITORIAL_TOOLS] = {
    {.name = "posting_waiting", .title = "List posting items waiting for a person", .annotations = DECLARE_READ_ONLY,
     .digest = "\x5f\x1a\x19\xc0\x4d\x5f\x69\xf6\x82\x3b\x3e\x48\x46\xce\x51\x6b\xeb\x1f\x23\x06\xd1\xf5\x1c\x19\x31\x78\x67\xb9\x17\x5a\x4e\xca",
     .description = "Lists draft and stale posts plus failed, unknown and waiting publications oldest first, with resolving actions.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}}}"},
    {.name = "posting_show", .title = "Show one post", .annotations = DECLARE_READ_ONLY,
     .digest = "\xc2\xfe\x54\xe0\x1f\xa1\x99\x24\xba\x0a\x3a\x7c\x50\x44\x95\x09\x02\x0b\xb7\x44\x55\xea\x51\x84\x80\xa3\xb6\xd7\x8f\xb9\x81\x05",
     .description = "Shows one post's metadata, content hash, text by blob reference, images, cuts and publications.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"post_id\"]}"},
    {.name = "posting_edit", .title = "Edit a post revision, text inline or as a blob", .annotations = 0,
     .digest = "\xf8\x1e\x1b\x5b\x12\xbf\xde\xed\xca\x4b\x84\x88\x7e\xee\xc2\x7b\x8f\xe8\xb0\xbb\x0f\x75\xad\x2e\x4a\xd4\x84\x4f\x8a\x11\x21\xb8",
     .description = "Creates the next post revision from text given inline or as an uploaded blob reference (at most 8192 bytes). "
                    "events: the ids of the events that a hand-written text names; left out, the list stays; [] empties it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"text\":{\"type\":\"string\",\"maxLength\":8192},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192}},\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false},"
               "\"events\":{\"type\":\"array\",\"maxItems\":8,\"items\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"description\":\"Ids of the events that the text names outside the seven days from start_utc; [] empties the list.\"},"
               "\"images\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}}},"
               "\"required\":[\"post_id\"]}"},
    {.name = "posting_approve", .title = "Approve a draft post", .annotations = 0,
     .digest = "\xe8\xad\x36\xd6\x9f\x48\xc8\x95\x50\x35\x55\x60\xd0\x4d\x09\x3b\x78\x26\xb3\x1b\x1a\x9c\x40\x23\x2f\x22\x7c\x92\x68\xdf\x06\xe8",
     .description = "Approves one draft post if the caller holds the approver right and the content hash matches.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"]}"},
    {.name = "posting_approve_period", .title = "Approve listed posts in a period", .annotations = 0,
     .digest = "\xb3\x6d\xed\xfd\x6f\x34\x72\x9b\x70\xdc\x16\xda\x1b\x8a\x57\x5a\xff\x0c\xc6\x5c\x49\xe2\x67\x35\xbd\x12\xf7\x59\x8f\xcb\x72\x8d",
     .description = "Approves up to 64 listed (post_id, content_hash) pairs whose events start inside [from_utc, to_utc]. "
                    "The period is that of the events, not of the time the posts go out.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_utc\":{\"type\":\"integer\"},\"to_utc\":{\"type\":\"integer\"},"
               "\"items\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}}},\"required\":[\"from_utc\",\"to_utc\",\"items\"]}"},
    {.name = "posting_reject", .title = "Reject a draft post", .annotations = 0,
     .digest = "\x88\xcc\xbc\x0f\xea\x27\x1b\x96\x91\xb1\xec\xc6\x2c\xa4\xf3\xab\x82\x7a\x48\x7f\xbb\x44\x0b\xc4\xc2\xe9\xc8\x76\xda\x6c\x36\x7c",
     .description = "Rejects a draft post with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"]}"},
    {.name = "posting_withdraw", .title = "Withdraw a post", .annotations = DECLARE_DESTRUCTIVE,
     .digest = "\xdf\x7b\x1e\x36\x4b\xbb\xaa\x4c\x12\xe2\x32\xbe\xce\xf8\xe4\x7d\x47\xc8\xe9\x7b\x6a\x1c\x34\x9c\xbd\x02\x96\x25\x73\x8c\x70\x01",
     .description = "Withdraws a post before publication with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"]}"},
    {.name = "posting_schedule", .title = "Schedule or reschedule an approved post", .annotations = 0,
     .digest = "\x24\x55\xe5\x09\x68\x49\x8c\xd9\x06\x94\xcf\xd8\x66\x00\xf7\x74\x86\x68\x38\xdd\xac\x5c\x50\x96\x77\xc5\x14\xc4\x25\xcd\x52\x01",
     .description = "Plans when an approved post goes out, or moves a planned one. With post_id alone it takes the time of the "
                    "channel's rhythm. at is a time of the venue, \"YYYY-MM-DD HH:MM\", or \"now\" to send right away. "
                    "due_utc gives the exact UTC second instead of at. The answer names the week day and the venue time.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"at\":{\"type\":\"string\",\"maxLength\":16},"
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"post_id\"]}"},
    {.name = "posting_where", .title = "Show where an event is live", .annotations = DECLARE_READ_ONLY,
     .digest = "\x92\x66\x83\x5c\xb1\xbb\xac\x21\xa2\xa0\xe3\x5c\xfe\xe3\x9b\x77\x47\xf9\xa6\xa6\x22\x6c\x38\xa4\xc9\x34\xe6\x1b\x0b\x3f\x6e\xc9",
     .description = "Lists every channel, post state, publication state and live address for one event id.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"event_id\"]}"},
    {.name = "posting_setup_show", .title = "Show editorial setup", .annotations = DECLARE_READ_ONLY,
     .digest = "\x35\xe7\xde\x39\x9c\x30\xae\xdd\xcb\x79\x25\x6c\x36\x6a\xb1\xd9\x03\xed\xca\x21\x5e\x12\x0c\x7e\xc2\x1c\x6b\xf0\xf4\xb2\xc1\x18",
     .description = "Shows editorial settings by section; uses a blob reference when long.",
     .schema = "{\"type\":\"object\",\"properties\":{\"section\":{\"type\":\"string\","
               "\"enum\":[\"all\",\"channels\",\"routes\",\"rules\",\"limits\",\"access\"]}}}"},
    {.name = "posting_channel_set", .title = "Set a posting channel", .annotations = 0,
     .digest = "\x73\xea\xaa\x03\x2e\x42\x26\x98\x40\x85\x6f\x13\x91\xbd\xe8\x16\xfc\x71\x83\xe8\x9c\x60\x40\x46\xc9\x19\x3a\x01\x8b\x1b\x68\x48",
     .description = "Sets channel mode (1-3), enabled state, language count (1-4) and label (a-z0-9_-).",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"mode\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":3},\"enabled\":{\"type\":\"boolean\"},"
               "\"lang_count\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}},"
               "\"required\":[\"channel\",\"mode\",\"enabled\",\"lang_count\",\"name\"]}"},
    {.name = "posting_channel_desc_set", .title = "Set a posting channel descriptor", .annotations = 0,
     .digest = "\x9b\xf9\x3f\xbf\x2f\x4e\x8f\x20\x66\x8c\xc7\xd8\x93\xba\x2e\x2e\xb5\xf0\x22\x13\xba\xaa\x4a\xf6\xc4\x04\x37\x14\x7c\xe8\x08\x91",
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
               "\"text_max_chars\":{\"type\":\"integer\",\"minimum\":0},\"caption_max_chars\":{\"type\":\"integer\",\"minimum\":0},"
               "\"image_max_bytes\":{\"type\":\"integer\",\"minimum\":0},\"sched_min_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"sched_max_s\":{\"type\":\"integer\",\"minimum\":0},\"rate_per_day\":{\"type\":\"integer\",\"minimum\":0},"
               "\"rate_per_hour\":{\"type\":\"integer\",\"minimum\":0},\"min_gap_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"title_max_chars\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"hashtag_max\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"image_min_width\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"image_min_height\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"aspect_min_x1000\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"aspect_max_x1000\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"aspect_pref_x1000\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"langs\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":4,\"items\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2}},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}},"
               "\"required\":[\"channel\",\"mode\",\"outcome_class\",\"service\",\"enabled\",\"langs\",\"name\"]}"},
    {.name = "posting_route_set", .title = "Set a posting route", .annotations = 0,
     .digest = "\xdf\xc7\x06\x1f\x4d\x9e\xcb\x94\xc4\xf7\x19\xac\x26\xa6\x3a\x47\xc4\x55\x13\xd5\x06\x61\x1b\x4d\x0f\x54\xc7\xa8\x42\xc5\xea\xa5",
     .description = "Sets a routing slot (1-64) linking events to a channel and lowercase language.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},\"brand\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8},"
               "\"kind_mask\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":15},\"enabled\":{\"type\":\"boolean\"},"
               "\"lang\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2},\"lead_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":7}},"
               "\"required\":[\"route_id\",\"channel\",\"brand\",\"kind_mask\",\"enabled\",\"lang\"]}"},
    {.name = "posting_route_ids_set", .title = "Set far-side route ids", .annotations = 0,
     .digest = "\xd6\xaa\x9b\xe4\xad\x25\x66\x82\xc2\x8d\x2e\x03\x9e\x62\xb8\x40\x76\xbf\xb2\x95\x2b\xb2\x75\x3c\x3d\x71\xf8\xa4\x65\xf9\xea\xe1",
     .description = "Sets up to 4 non-secret far-side destination ids for a channel or route slot.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"destinations\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"kind\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8},"
               "\"value\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64}},\"required\":[\"kind\",\"value\"],\"additionalProperties\":false}}},"
               "\"required\":[\"route_id\",\"channel\",\"destinations\"]}"},
    {.name = "posting_image_base_set", .title = "Set public HTTPS image base", .annotations = 0,
     .digest = "\xce\x5a\x4a\x27\x14\x6c\xaa\x5e\xba\x14\x39\x1e\xa0\x7a\xe8\x81\xc7\x7b\xe1\x23\x72\xef\x6a\x45\xad\x06\x82\xf7\x3d\x70\xef\x1c",
     .description = "Sets a public https:// image base prefix (9-256 bytes) or clears it with an empty string.",
     .schema = "{\"type\":\"object\",\"properties\":{\"base_url\":{\"type\":\"string\",\"maxLength\":256}},"
               "\"required\":[\"base_url\"]}"},
    {.name = "posting_limits_set", .title = "Set editorial limits", .annotations = 0,
     .digest = "\xdd\xab\xc9\xd0\xe1\x56\x4d\x13\xd1\xbf\xba\x74\x1e\xf0\xc8\x28\xf9\xbd\xce\xf1\x84\x72\x99\x3c\x9c\xe7\xfd\x49\x3e\x03\x00\xb1",
     .description = "Sets missed_limit_s (60-604800) and or planning_window_days (1-365).",
     .schema = "{\"type\":\"object\",\"properties\":{\"missed_limit_s\":{\"type\":\"integer\",\"minimum\":60,\"maximum\":604800},"
               "\"planning_window_days\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":365}}}"},
    {.name = "posting_editors_set", .title = "Set editorial role", .annotations = 0,
     .digest = "\xd9\xd8\x36\x57\x80\x13\x62\x3d\xc7\x73\xbf\x1a\xa6\x3b\x46\xc9\xc5\xfd\x22\x57\xbf\x44\xd1\xe6\x5b\x0d\xdc\x03\xd0\x9a\xfc\xad",
     .description = "Sets a person's editorial role (0 none, 1 reader, 2 editor).",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"role\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2}},\"required\":[\"person\",\"role\"]}"},
    {.name = "posting_approvers_set", .title = "Set post approver right", .annotations = 0,
     .digest = "\x78\x60\xd6\x7b\x48\x21\x0d\x39\x6a\x5f\xf4\x84\xc3\x5d\x9a\x42\x19\x38\x53\x1c\x19\x64\x0f\xda\x9e\x15\x51\x70\xa6\xeb\x79\xf7",
     .description = "Enables or disables a person's right to approve posting drafts.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"person\",\"enabled\"]}"},
    {.name = "posting_rule_set", .title = "Set or remove editorial rules", .annotations = 0,
     .digest = "\x86\x95\x2c\xfd\x77\xbe\xc6\x63\xc6\xbd\x21\x33\xae\x31\xe9\xab\x41\x31\x94\xf4\x88\xc3\xb1\x10\x71\x00\xdc\x86\xff\x64\xe6\x26",
     .description = "Sets zone, cadence, quiet date, term, slot, week batch, story, draft form of a route, picture prefix of a channel, "
                    "test or live bot of a Telegram channel (test_account) or the messages about alerts to a staff chat (notices).",
     .schema = "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\","
               "\"enum\":[\"zone\",\"cadence\",\"quiet_date_add\",\"quiet_date_remove\",\"term_add\","
               "\"term_remove\",\"slot_set\",\"slot_remove\",\"week_batch_add\",\"week_batch_remove\",\"route_story\",\"route_form\",\"image_form\","
               "\"test_account\",\"notices\"]},"
               "\"std_offset_s\":{\"type\":\"integer\",\"minimum\":-64800,\"maximum\":64800},"
               "\"dst_offset_s\":{\"type\":\"integer\",\"minimum\":-64800,\"maximum\":64800},"
               "\"dst_start_month\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":12},"
               "\"dst_start_hour_utc\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},"
               "\"dst_end_month\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":12},"
               "\"dst_end_hour_utc\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},\"lead_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"min_gap_s\":{\"type\":\"integer\",\"minimum\":0},\"max_per_day\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},"
               "\"pref_hour\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":23},\"pref_minute\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":59},"
               "\"quiet_weekdays\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":127},\"forbid_prices\":{\"type\":\"boolean\"},"
               "\"order_rank\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":16},\"story\":{\"type\":\"boolean\"},"
               "\"route_id\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":64,"
               "\"description\":\"route_story and route_form.\"},"
               "\"enabled\":{\"type\":\"boolean\",\"description\":\"route_form: false removes it. notices: true sends."
               " test_account: true is the test bot, false the live bot.\"},"
               "\"parts\":{\"type\":\"array\",\"items\":{\"enum\":[\"title\",\"date\",\"short\",\"full\",\"lineup\",\"dress\",\"prices\"]}},"
               "\"date_style\":{\"enum\":[\"short\",\"long\"]},"
               "\"lang_two\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2},"
               "\"text_max_chars\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192},"
               "\"image_max\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4},"
               "\"variants\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"string\",\"maxLength\":32}},"
               "\"prefix\":{\"type\":\"string\",\"maxLength\":160,\"description\":\"image_form: empty clears.\"},"
               "\"daily\":{\"type\":\"string\",\"maxLength\":5,\"description\":\"notices: HH:MM; without any field it only shows.\"},"
               "\"chat\":{\"type\":\"string\",\"maxLength\":14,\"description\":\"notices: number of a private group, -100...; empty takes it away.\"},"
               "\"quiet_from\":{\"type\":\"string\",\"maxLength\":5},\"quiet_to\":{\"type\":\"string\",\"maxLength\":5},"
               "\"local_day\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":84005},"
               "\"term\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64},"
               "\"event_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"kind\"]}"},
    {.name = "posting_alerts", .title = "List open posting alerts", .annotations = DECLARE_READ_ONLY,
     .digest = "\x2a\x55\xfc\x89\x83\x38\xbc\xde\x14\x9a\xcc\x73\x05\x52\xec\x26\xf3\x97\xb6\xce\xd2\x20\xb4\xf3\xe5\x92\x48\xb3\x39\x0b\xeb\x03",
     .description = "Lists open posting alerts newest first with kind, subject, reason, times, count and resolving action.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}}}"},
    {.name = "posting_waiting_all", .title = "Summarize everything waiting for a person", .annotations = DECLARE_READ_ONLY,
     .digest = "\x81\xe8\x79\xd8\x8e\x48\x65\x93\xa4\xac\x7d\x2d\x92\x73\x62\x1b\x78\x8e\x76\x65\xf5\x80\x71\x91\x8e\x52\x73\xe0\x74\x84\xf0\xcf",
     .description = "Summarizes counts, oldest age and resolving action for drafts, waiting publications, "
                    "unknowns, manual packs, desk stops and halted channels, with per-site open stops.",
     .schema = "{\"type\":\"object\",\"properties\":{}}"},
    {.name = "posting_clear", .title = "Clear an open desk stop", .annotations = 0,
     .digest = "\xc9\x51\x36\x8e\x3c\x6e\xed\xf3\x7c\x07\x67\x54\x28\xef\x78\x7e\xe9\x6d\xf1\xae\xcc\x79\x7a\x27\xf5\x0a\xdc\x49\xe4\x17\xa0\x70",
     .description = "Closes the open desk stop for one site and stop reason after a person handled it at the console.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"site_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535},"
               "\"stop_reason\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":11}},"
               "\"required\":[\"site_id\",\"stop_reason\"]}"},
    {.name = "posting_compose", .title = "Compose a draft post from text", .annotations = 0,
     .digest = "\x89\xed\xe9\x64\xd7\xc6\x22\x50\x99\xf6\xa9\x5a\xdc\x68\x34\x70\x2b\xac\x51\x3d\x42\x48\x32\xf1\x0e\x6d\x10\xf9\x67\x3a\x7f\x69",
     .description = "Creates a draft post from the given text and, with image_url, one finished picture; one key makes one post. "
                    "events: the ids of the events outside the seven days from start_utc that the text names, so that a change of one of them holds the post. "
                    "With only post_id and image_url it replaces that post's picture. "
                    "With week, channel and lang (and optional brand, links, with_picture) it proposes a weekly round-up text without storing anything.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"key\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64,\"pattern\":\"^[a-z0-9-]{1,64}$\"},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"lang\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2},"
               "\"brand\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8},"
               "\"start_utc\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":7258031999},"
               "\"text\":{\"type\":\"string\",\"maxLength\":8192},"
               "\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"image_url\":{\"type\":\"string\",\"maxLength\":256},"
               "\"events\":{\"type\":\"array\",\"maxItems\":8,\"items\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"description\":\"Ids of the events that the text names outside the seven days from start_utc; [] empties the list.\"},"
               "\"week\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"pattern\":\"^[0-9]{4}-[0-9]{2}-[0-9]{2}$\"},"
               "\"links\":{\"type\":\"boolean\"},"
               "\"with_picture\":{\"type\":\"boolean\"}}}"},
    {.name = "posting_resolve", .title = "Settle a post whose answer was lost", .annotations = 0,
     .digest = "\x9c\x6c\xf8\x34\xa2\xcf\xde\x2c\x67\xf6\x07\x0e\xb9\xa8\x2a\xc5\x90\x3c\x16\x3f\xcb\xab\xb4\xd4\xac\x10\xd4\xf4\xc9\x39\x83\x94",
     .description = "Settles a publication whose channel answer was lost. With only pub_id it changes nothing and says how to check."
                    " After the look: outcome online records it as live (message or url makes it possible to change and delete it),"
                    " send_again sends it once more, not_online closes it.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"outcome\":{\"type\":\"string\",\"enum\":[\"online\",\"send_again\",\"not_online\"]},"
               "\"message\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":128},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"pub_id\"]}"},
};

const declare_tool posting_system_as_tools[POSTING_ASSIST_TOOLS] = {
    {.name = "posting_desk_claim", .title = "Claim the next desk job", .annotations = 0,
     .digest = "\x76\x6f\x2f\xdc\x23\x05\x18\x60\xcd\xe0\x7f\x2d\x40\x12\xaa\x50\xe3\x67\x6b\xdf\xcc\x85\xd8\x90\xf6\x0d\xc8\x36\x4f\xd2\x75\xcc",
     .description = "Claims the next due desk job for the authorized desk identity, returning content by reference.",
     .schema = "{\"type\":\"object\",\"properties\":{}}"},
    {.name = "posting_desk_report", .title = "Report a desk job result", .annotations = 0,
     .digest = "\x01\xdf\x3b\x7f\x1f\x49\x84\x10\x6f\xbd\xa5\xc7\x1a\x7a\x76\x8f\x8a\x10\x86\xdd\x11\x90\x23\x7f\x36\x07\x37\x5c\xd5\x71\x5d\x66",
     .description = "Reports live, failed, unknown or stopped with lease_seq and SHA-256 evidence hashes.",
     .schema = "{\"type\":\"object\",\"properties\":{\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},\"lease_seq\":{\"type\":\"integer\",\"minimum\":1},"
               "\"result\":{\"type\":\"string\",\"enum\":[\"live\",\"failed\",\"unknown\",\"stopped\"]},"
               "\"reason\":{\"type\":\"string\",\"maxLength\":64},\"stop_reason\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":11},"
               "\"submitted\":{\"type\":\"boolean\"},\"url\":{\"type\":\"string\",\"maxLength\":512},"
               "\"evidence_hashes\":{\"type\":\"array\",\"maxItems\":8,\"items\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}}},"
               "\"required\":[\"job_id\",\"pub_id\",\"lease_seq\",\"result\",\"stop_reason\",\"submitted\","
               "\"evidence_hashes\"]}"},
    {.name = "posting_desk_renew", .title = "Renew a desk job lease", .annotations = 0,
     .digest = "\x87\xed\x1b\x3f\x23\x5d\xa3\x98\xc4\x1f\x28\xfd\x34\xc8\xc6\x6c\x5a\x4e\xcd\xf6\xc3\x1c\x9d\x59\x2c\xbb\xbb\x5d\xc8\x9b\x55\xd5",
     .description = "Extends the lease of the job held by the authorized desk identity.",
     .schema = "{\"type\":\"object\",\"properties\":{\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1}},\"required\":[\"job_id\",\"lease_seq\"]}"},
    {.name = "posting_desk_setup_show", .title = "Show desk setup", .annotations = DECLARE_READ_ONLY,
     .digest = "\x71\xb4\x90\x32\xe3\xd3\x07\xc8\x6e\xe4\x63\x0a\xb9\x36\xe3\x01\x56\xc0\xd4\x39\x7d\x67\x1c\xc8\xc2\x49\xf5\xf0\xad\x6c\x27\x44",
     .description = "Shows desk callers, lease minutes, site ids and configured playbooks.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}}}"},
    {.name = "posting_desk_caller_set", .title = "Set desk caller", .annotations = 0,
     .digest = "\x52\xf3\xdb\xf2\x45\x79\xd0\x90\x95\xc3\x2e\x7f\x2d\xe4\x48\x84\xf2\x9b\x73\x7d\x07\xf4\x77\xc9\xb9\x4b\x2d\xb8\x74\x22\x9f\x7f",
     .description = "Enables or disables a desk caller id (person >= 1, max 16 active).",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"person\",\"enabled\"]}"},
    {.name = "posting_desk_site_set", .title = "Set desk site mapping", .annotations = 0,
     .digest = "\x71\x15\x47\xe7\xd6\xe6\x57\x3a\x42\xb9\x44\x2f\x49\xae\xd1\xfb\xf8\x2a\xc0\x18\xe8\x50\x50\x11\x12\x34\xbe\x41\x0d\xc6\x3b\x88",
     .description = "Sets channel (1-16), site_id (1-65535) and flags (0-3) for desk publishing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"site_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535},\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":3}},"
               "\"required\":[\"channel\",\"site_id\",\"flags\"]}"},
    {.name = "posting_desk_lease_set", .title = "Set desk lease minutes", .annotations = 0,
     .digest = "\xc8\x03\x82\xa5\x4d\x0c\x0f\xf6\x1c\x37\x48\xb5\xb8\x49\x96\xfa\x01\x2c\x5c\x97\x31\x90\x6f\x57\x1b\x79\x31\x34\x71\xc2\xe3\xb1",
     .description = "Sets the desk worker job lease length between 1 and 120 minutes.",
     .schema = "{\"type\":\"object\",\"properties\":{\"lease_minutes\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":120}},"
               "\"required\":[\"lease_minutes\"]}"},
    {.name = "posting_playbook_set", .title = "Set channel playbook", .annotations = 0,
     .digest = "\x65\x8e\x96\x21\x0e\x89\x02\xab\xa1\x57\xbb\xe3\x5c\xd1\xda\xfb\x27\x29\x9f\xc2\xae\x48\x3f\x02\x2f\xeb\xcb\xe2\xa5\x6c\x49\x3b",
     .description = "Sets a channel's playbook name ([a-z][a-z0-9_]*, 1-32 bytes) and non-zero 64-hex SHA-256 hash.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"playbook_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},"
               "\"required\":[\"channel\",\"name\",\"playbook_hash\"]}"},
    {.name = "posting_manual_list", .title = "List waiting manual packs", .annotations = DECLARE_READ_ONLY,
     .digest = "\x12\x4c\x04\x36\xe4\x01\x52\x29\x3b\x12\x93\xfa\xd8\x2a\x72\x5d\xdb\x96\x80\xfb\x27\xfc\x85\xe1\xf2\x27\xa1\x2b\x5e\x99\xfd\x2d",
     .description = "Lists waiting manual posting packs oldest first (at most 16 per page, no text).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}}}"},
    {.name = "posting_manual_pack", .title = "Show one manual pack", .annotations = DECLARE_READ_ONLY,
     .digest = "\xe7\x43\x69\xb6\x16\x17\x4e\x5b\xf8\x07\x11\xa4\xe0\x1f\x5e\x57\x93\x9e\xd3\x9b\x69\xbc\xc2\x66\x38\x0e\x37\xba\x65\x42\x47\x87",
     .description = "Returns one manual pack with approved text by blob reference, images, checklist and site name.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32}},"
               "\"required\":[\"pub_id\"]}"},
    {.name = "posting_manual_posted", .title = "Record manual post link", .annotations = 0,
     .digest = "\x7b\xf6\xf0\x9f\x12\x51\x51\xc9\xab\x5e\x3f\x03\x38\x01\x54\x8e\x67\x87\xbf\x54\x61\x4e\xff\x8c\x6f\x57\x43\xd9\x73\xd8\x47\xec",
     .description = "Records the live HTTPS address for a waiting manual pack; repeating the same link changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512},"
               "\"checklist_checked\":{\"type\":\"boolean\"}},"
               "\"required\":[\"pub_id\",\"url\"]}"},
    {.name = "posting_manual_skip", .title = "Skip a manual pack", .annotations = 0,
     .digest = "\xde\x74\x26\xc4\xa1\xff\x55\x1f\xf3\x69\x39\x9f\x98\x94\x18\x13\xb3\x39\x53\x8b\xa0\x1e\xf8\x8f\x70\xaf\x30\x80\x68\x56\xe5\x4d",
     .description = "Closes a waiting manual pack without posting using reason code 1 to 5.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"close_reason\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":5}},"
               "\"required\":[\"pub_id\",\"close_reason\"]}"},
    {.name = "posting_desk_blob", .title = "Fetch leased desk job text blob", .annotations = DECLARE_READ_ONLY,
     .digest = "\x2d\xed\x55\xbc\x26\xd0\xd9\x7a\x40\x75\x37\xba\xf6\xd9\xe6\xb2\x9d\xc2\x83\x10\x2a\xbc\x33\xcf\x29\x76\xee\x3f\xeb\x54\x8c\x15",
     .description = "Returns the approved text blob bytes for the job currently held under a live lease.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1},"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},"
               "\"required\":[\"job_id\",\"lease_seq\",\"hash\"]}"},
};
