#include "systems/posting/system/src/posting_system_tables.h"

const declare_tool posting_system_ed_tools[POSTING_EDITORIAL_TOOLS] = {
    {.name = "posting_waiting", .title = "List posting items waiting for a person", .annotations = DECLARE_READ_ONLY,
     .digest = "\xcc\xf6\x44\x66\x1a\x29\xda\x50\x71\x04\x96\xde\xa9\xe9\xe6\x28\x7a\xf1\x1e\xbc\x70\xc8\x57\x52\x47\x87\x78\x91\x51\x31\x27\xd8",
     .description = "Lists draft and stale posts plus failed, unknown and waiting publications oldest first, with resolving actions.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_show", .title = "Show one post", .annotations = DECLARE_READ_ONLY,
     .digest = "\x69\x81\x18\x51\x6d\x62\x17\xc1\x4b\xaf\xee\x95\x73\xee\x60\x47\x85\x03\x6f\x2a\x64\x0b\xb6\xf6\xa3\x76\x42\x7b\x2a\x83\x61\x93",
     .description = "Shows one post's metadata, content hash, text by blob reference, images, cuts and publications.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_edit", .title = "Edit a post revision, text inline or as a blob", .annotations = 0,
     .digest = "\x32\x09\xbb\x44\xf2\xa3\x90\x46\x0f\xe4\x59\xb6\x14\x33\x54\x87\x86\xb4\x65\x4c\x1f\x1e\x6a\xf5\x21\x1c\xbe\xa8\x93\xc6\xa3\xe1",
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
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_approve", .title = "Approve a draft post", .annotations = 0,
     .digest = "\xca\x27\xcf\x92\xa3\x79\x2c\x97\xea\x78\x76\xe4\x02\x84\x84\x28\x73\xf6\x24\x5a\xa2\x19\xc8\x8c\xb0\x82\x3c\xc0\xfd\xda\x21\xc5",
     .description = "Approves one draft post if the caller holds the approver right and the content hash matches.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_approve_period", .title = "Approve listed posts in a period", .annotations = 0,
     .digest = "\xc6\x9b\xb9\xf4\x1e\xdd\x35\x21\x01\x2d\x4f\xc6\xb0\xfd\xea\x9f\x65\xcf\x54\x97\xb5\x53\x3f\xa7\xeb\x39\xf0\xd4\xce\x1e\xab\x7c",
     .description = "Approves up to 64 listed (post_id, content_hash) pairs whose events start inside [from_utc, to_utc]. "
                    "The period is that of the events, not of the time the posts go out.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_utc\":{\"type\":\"integer\"},\"to_utc\":{\"type\":\"integer\"},"
               "\"items\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}}},\"required\":[\"from_utc\",\"to_utc\",\"items\"],\"additionalProperties\":false}"},
    {.name = "posting_reject", .title = "Reject a draft post", .annotations = 0,
     .digest = "\xc4\x5a\xcc\x31\x99\xe6\x59\x05\xbf\xe1\xb2\x91\x63\x1f\x6a\x8d\x5b\x0c\x2c\x83\x03\x41\x98\xc1\x83\xa2\xd6\xe3\x4d\x02\x8a\x7e",
     .description = "Rejects a draft post with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_withdraw", .title = "Withdraw a post", .annotations = DECLARE_DESTRUCTIVE,
     .digest = "\x38\x59\xaf\x29\xce\x96\x71\x79\x94\x17\x0b\x13\xc3\x56\x7d\xcd\xde\x92\x66\x53\x34\xd0\x99\xea\x4e\xfc\x72\x02\x55\xca\xfb\xcf",
     .description = "Withdraws a post before publication with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_schedule", .title = "Schedule or reschedule an approved post", .annotations = 0,
     .digest = "\xee\x74\x3a\x4f\x62\xed\xd4\xf9\x64\xa1\xc7\xe1\xa2\x4a\x57\x5a\x4f\xe4\x6f\xc3\x67\x57\x08\x8d\xae\x10\x06\xc2\x87\x88\x27\x17",
     .description = "Plans when an approved post goes out, or moves a planned one. With post_id alone it takes the time of the "
                    "channel's rhythm. at is a time of the venue, \"YYYY-MM-DD HH:MM\", or \"now\" to send right away. "
                    "due_utc gives the exact UTC second instead of at. The answer names the week day and the venue time.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"at\":{\"type\":\"string\",\"maxLength\":16},"
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_where", .title = "Show where an event is live", .annotations = DECLARE_READ_ONLY,
     .digest = "\xce\x58\xc2\x11\x53\x96\x4a\x5c\xdd\x27\x96\x4c\xd4\xac\xe5\xf6\x92\x8c\x80\xcb\xc9\xbd\x90\x2b\x84\x9b\x92\x95\xbf\x61\xb5\x4b",
     .description = "Lists every channel, post state, publication state and live address for one event id.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"event_id\"],\"additionalProperties\":false}"},
    {.name = "posting_setup_show", .title = "Show editorial setup", .annotations = DECLARE_READ_ONLY,
     .digest = "\xd4\xfe\x00\x85\xdc\x9b\x0a\x61\x37\x65\xb2\x1f\x91\x63\x28\x29\x03\x30\xe5\x45\x72\x1a\x10\x1e\x46\x33\x80\x38\x44\x80\x27\x7e",
     .description = "Shows editorial settings by section; uses a blob reference when long.",
     .schema = "{\"type\":\"object\",\"properties\":{\"section\":{\"type\":\"string\","
               "\"enum\":[\"all\",\"channels\",\"routes\",\"rules\",\"limits\",\"access\"]}},\"additionalProperties\":false}"},
    {.name = "posting_channel_set", .title = "Set a posting channel", .annotations = 0,
     .digest = "\x5f\x59\xc3\xcf\xaf\xf6\x4e\x68\x2b\xd3\x31\xec\xb0\x48\xae\x87\xc8\x18\x6c\xd3\x3b\xe6\x4a\x79\x27\x62\xc8\xa1\x5e\x59\x9a\x23",
     .description = "Sets channel mode (1-3), enabled state, language count (1-4) and label (a-z0-9_-).",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"mode\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":3},\"enabled\":{\"type\":\"boolean\"},"
               "\"lang_count\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}},"
               "\"required\":[\"channel\",\"mode\",\"enabled\",\"lang_count\",\"name\"],\"additionalProperties\":false}"},
    {.name = "posting_channel_desc_set", .title = "Set a posting channel descriptor", .annotations = 0,
     .digest = "\x5d\xbb\x5d\x3e\xbd\xaf\xe2\x9e\xaa\xca\x41\x3e\x0e\xa6\x6b\xf9\xff\x8a\x47\xf7\x41\x54\xdd\xf8\x12\x90\x24\x38\xb2\x14\xe4\x68",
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
               "\"required\":[\"channel\",\"mode\",\"outcome_class\",\"service\",\"enabled\",\"langs\",\"name\"],\"additionalProperties\":false}"},
    {.name = "posting_route_set", .title = "Set a posting route", .annotations = 0,
     .digest = "\xf1\x24\x8e\x0e\xc6\xc5\x49\x39\x8d\x17\xc5\xde\x80\x93\x7e\xa9\xe9\xc5\xff\xb7\xea\x2d\x76\xe6\x92\x67\xc6\x0e\xb4\x00\xfa\x16",
     .description = "Sets a routing slot (1-64) linking events to a channel and lowercase language.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},\"brand\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8},"
               "\"kind_mask\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":15},\"enabled\":{\"type\":\"boolean\"},"
               "\"lang\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2},\"lead_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":7}},"
               "\"required\":[\"route_id\",\"channel\",\"brand\",\"kind_mask\",\"enabled\",\"lang\"],\"additionalProperties\":false}"},
    {.name = "posting_route_ids_set", .title = "Set far-side route ids", .annotations = 0,
     .digest = "\x44\xf4\xf2\x4e\x5a\xc6\x85\x5b\xeb\x9b\xb9\xbe\x39\xa6\x8a\x7b\xd6\xc2\xe7\xe0\x13\x73\x80\xdd\xd3\xbb\xcd\x9e\x03\xc6\xfc\x02",
     .description = "Sets up to 4 non-secret far-side destination ids for a channel or route slot.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"destinations\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"kind\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8},"
               "\"value\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64}},\"required\":[\"kind\",\"value\"],\"additionalProperties\":false}}},"
               "\"required\":[\"route_id\",\"channel\",\"destinations\"],\"additionalProperties\":false}"},
    {.name = "posting_image_base_set", .title = "Set public HTTPS image base", .annotations = 0,
     .digest = "\x2a\xea\x00\x62\xb8\x85\xae\xbc\x0f\x78\x75\xec\xbd\xb5\x5f\xeb\x14\xd3\xf6\xe1\x66\xbe\xb0\x89\x02\xe6\x2d\x65\x64\xe6\x23\xb9",
     .description = "Sets a public https:// image base prefix (9-256 bytes) or clears it with an empty string.",
     .schema = "{\"type\":\"object\",\"properties\":{\"base_url\":{\"type\":\"string\",\"maxLength\":256}},"
               "\"required\":[\"base_url\"],\"additionalProperties\":false}"},
    {.name = "posting_limits_set", .title = "Set editorial limits", .annotations = 0,
     .digest = "\x20\xc7\x2b\x24\xe2\x52\xe6\x47\x93\xd6\x15\x1c\xc7\x4c\xc7\x09\x72\x2a\x9b\x02\x6e\x4e\x3a\x08\xa9\x3b\x56\x51\x5b\xaf\x88\xc3",
     .description = "Sets missed_limit_s (60-604800) and or planning_window_days (1-365).",
     .schema = "{\"type\":\"object\",\"properties\":{\"missed_limit_s\":{\"type\":\"integer\",\"minimum\":60,\"maximum\":604800},"
               "\"planning_window_days\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":365}},\"additionalProperties\":false}"},
    {.name = "posting_editors_set", .title = "Set editorial role", .annotations = 0,
     .digest = "\xbb\xfa\x6c\x6f\xf3\x2d\xe7\x01\xee\xbd\xaf\xff\x6b\xe2\x57\x49\x2d\x68\xb2\x7f\xa5\x53\x1a\x3e\xe9\x12\xe5\x07\xb9\x93\x2a\xf1",
     .description = "Sets a person's editorial role (0 none, 1 reader, 2 editor).",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"role\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2}},\"required\":[\"person\",\"role\"],\"additionalProperties\":false}"},
    {.name = "posting_approvers_set", .title = "Set post approver right", .annotations = 0,
     .digest = "\x6b\x6e\x84\x43\xa0\x81\x6e\xd9\xd4\x23\xb9\x41\xb5\x6a\x98\xa0\x5b\xb6\x65\xe5\x10\x6b\x0b\x0f\x1b\x61\x0b\xe9\x7b\xbf\x7b\x14",
     .description = "Enables or disables a person's right to approve posting drafts.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"person\",\"enabled\"],\"additionalProperties\":false}"},
    {.name = "posting_rule_set", .title = "Set or remove editorial rules", .annotations = 0,
     .digest = "\x35\x53\x65\x3f\xf4\x3f\x45\x77\xeb\x89\x00\x7b\xcb\x68\xa7\x74\xfd\xd4\x4f\xee\x32\x30\x3b\xbb\xe5\xb4\x7d\x3a\x35\x8d\xc0\x8b",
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
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"kind\"],\"additionalProperties\":false}"},
    {.name = "posting_alerts", .title = "List open posting alerts", .annotations = DECLARE_READ_ONLY,
     .digest = "\xed\x33\xe0\x33\x7a\x2a\x84\xed\xdc\x0b\xf3\x7e\x92\xfe\xff\x48\x6f\x1c\x22\x3b\x10\xae\xe3\x73\x60\xbc\x69\x87\x21\x0b\x49\xac",
     .description = "Lists open posting alerts newest first with kind, subject, reason, times, count and resolving action.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_waiting_all", .title = "Summarize everything waiting for a person", .annotations = DECLARE_READ_ONLY,
     .digest = "\xbf\x03\xe1\x5b\x09\x9d\x84\xd3\xba\x2a\xe8\xbe\x26\x93\x08\x47\x4e\xd3\x8e\x10\x57\x5c\xc1\xdc\x22\x22\xbe\x90\x31\x01\xeb\x1c",
     .description = "Summarizes counts, oldest age and resolving action for drafts, waiting publications, "
                    "unknowns, manual packs, desk stops and halted channels, with per-site open stops.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}"},
    {.name = "posting_clear", .title = "Clear an open desk stop", .annotations = 0,
     .digest = "\x4a\x48\x08\x97\x87\x19\x0e\x2a\xad\x50\x4d\x80\x23\x1b\xb6\x3e\x5e\x2f\xee\x70\x86\x31\x77\xa5\x5e\x5a\x6e\xb6\x03\xe8\x20\x4a",
     .description = "Closes the open desk stop for one site and stop reason after a person handled it at the console.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"site_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535},"
               "\"stop_reason\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":11}},"
               "\"required\":[\"site_id\",\"stop_reason\"],\"additionalProperties\":false}"},
    {.name = "posting_compose", .title = "Compose a draft post from text", .annotations = 0,
     .digest = "\x56\xa0\x78\x8a\xb7\x27\xa5\x0d\xf5\x18\x04\x45\x7c\xe8\xb3\xc5\x3f\xbb\x9e\x54\xa4\x60\x99\x4c\xae\x25\xcf\x93\x28\xe7\x4b\xec",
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
               "\"with_picture\":{\"type\":\"boolean\"}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_resolve", .title = "Settle a post whose answer was lost", .annotations = 0,
     .digest = "\xaa\x66\x13\xa5\xbd\xad\x42\x2b\x93\x97\xb3\x6d\x49\xbe\x7d\xd6\x96\x2c\x59\x85\x44\xc7\x28\x64\xae\x90\x5d\x07\xfd\xa5\xf8\xba",
     .description = "Settles a publication whose channel answer was lost. With only pub_id it changes nothing and says how to check."
                    " After the look: outcome online records it as live (message or url makes it possible to change and delete it),"
                    " send_again sends it once more, not_online closes it.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"outcome\":{\"type\":\"string\",\"enum\":[\"online\",\"send_again\",\"not_online\"]},"
               "\"message\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":128},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"pub_id\"],\"additionalProperties\":false}"},
};

const declare_tool posting_system_as_tools[POSTING_ASSIST_TOOLS] = {
    {.name = "posting_desk_claim", .title = "Claim the next desk job", .annotations = 0,
     .digest = "\xda\xb2\x26\xa9\x0f\xe0\xb8\xf6\x63\xec\x41\x3f\x0b\x01\x94\x23\x95\x57\xa7\xb2\x19\x16\x3f\x0f\xaf\xcc\x5a\x55\x64\x8c\x3f\xb0",
     .description = "Claims the next due desk job for the authorized desk identity, returning content by reference.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}"},
    {.name = "posting_desk_report", .title = "Report a desk job result", .annotations = 0,
     .digest = "\xd0\xed\x23\x08\xbf\x68\x56\xdd\xb7\x3f\x19\x4e\x78\xfa\xe2\x42\xbf\x63\xe1\xb8\x43\x9e\x74\xe6\xe8\x75\xa0\x17\xcb\xc8\x0b\x03",
     .description = "Reports live, failed, unknown or stopped with lease_seq and SHA-256 evidence hashes.",
     .schema = "{\"type\":\"object\",\"properties\":{\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},\"lease_seq\":{\"type\":\"integer\",\"minimum\":1},"
               "\"result\":{\"type\":\"string\",\"enum\":[\"live\",\"failed\",\"unknown\",\"stopped\"]},"
               "\"reason\":{\"type\":\"string\",\"maxLength\":64},\"stop_reason\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":11},"
               "\"submitted\":{\"type\":\"boolean\"},\"url\":{\"type\":\"string\",\"maxLength\":512},"
               "\"evidence_hashes\":{\"type\":\"array\",\"maxItems\":8,\"items\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}}},"
               "\"required\":[\"job_id\",\"pub_id\",\"lease_seq\",\"result\",\"stop_reason\",\"submitted\","
               "\"evidence_hashes\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_renew", .title = "Renew a desk job lease", .annotations = 0,
     .digest = "\xd5\xd3\x25\x13\xe8\xb1\x2a\xab\x03\x95\xf1\x5d\x57\x2a\x94\xeb\x46\xc3\x3b\xa0\x87\xfa\xbe\x9c\xde\x87\x70\x3e\xd6\x2f\x1c\xc9",
     .description = "Extends the lease of the job held by the authorized desk identity.",
     .schema = "{\"type\":\"object\",\"properties\":{\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1}},\"required\":[\"job_id\",\"lease_seq\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_setup_show", .title = "Show desk setup", .annotations = DECLARE_READ_ONLY,
     .digest = "\xfb\xe2\x76\x77\xa3\xe4\xe8\x3b\xbe\xda\x4b\x2c\x07\xa2\x66\x20\x50\x02\x8b\x72\x21\x89\xe1\x66\x83\x13\x69\x6c\x0c\x35\x27\x81",
     .description = "Shows desk callers, lease minutes, site ids and configured playbooks.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_desk_caller_set", .title = "Set desk caller", .annotations = 0,
     .digest = "\x18\xf0\xdd\xdd\xd8\xca\x04\xb8\xb2\xfd\x2d\xf7\xcc\x5c\xcf\x76\x57\xc8\x18\x9a\x92\xaa\x9c\x6c\x9d\x6c\x58\xf3\x2b\x25\x29\x80",
     .description = "Enables or disables a desk caller id (person >= 1, max 16 active).",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"person\",\"enabled\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_site_set", .title = "Set desk site mapping", .annotations = 0,
     .digest = "\xba\x45\x36\x63\xd0\xc6\x4b\x41\x89\x25\x7a\xa9\x4a\xf3\xbd\xbb\x02\xb6\x19\x34\x64\xfb\x72\x8e\xf2\x2f\xd0\xba\xb4\x51\xbb\xea",
     .description = "Sets channel (1-16), site_id (1-65535) and flags (0-3) for desk publishing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"site_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535},\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":3}},"
               "\"required\":[\"channel\",\"site_id\",\"flags\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_lease_set", .title = "Set desk lease minutes", .annotations = 0,
     .digest = "\x58\x03\x7a\x76\x1f\x95\xbc\xa4\x42\x3a\xbc\xac\x54\x36\x09\x5e\x71\xbc\xc6\x52\x36\x9b\x75\x56\xcc\x7d\xc7\xbd\x76\x62\xb7\xc2",
     .description = "Sets the desk worker job lease length between 1 and 120 minutes.",
     .schema = "{\"type\":\"object\",\"properties\":{\"lease_minutes\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":120}},"
               "\"required\":[\"lease_minutes\"],\"additionalProperties\":false}"},
    {.name = "posting_playbook_set", .title = "Set channel playbook", .annotations = 0,
     .digest = "\x9c\x65\xf0\xf7\x71\x55\xff\xe3\xd0\x80\x37\x54\xf0\x4e\x2f\x04\x27\xb0\x20\xd2\xff\x19\x97\x47\xe9\x5a\x1e\x53\x11\xe2\xdb\x1f",
     .description = "Sets a channel's playbook name ([a-z][a-z0-9_]*, 1-32 bytes) and non-zero 64-hex SHA-256 hash.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"playbook_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},"
               "\"required\":[\"channel\",\"name\",\"playbook_hash\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_list", .title = "List waiting manual packs", .annotations = DECLARE_READ_ONLY,
     .digest = "\xae\xb8\xa6\xb0\x25\x51\xa0\x8f\x1f\x0e\x7a\x4c\x32\x5b\xf9\x2b\x60\x8f\x3e\xa0\x53\x19\x7b\x45\x0e\x1a\x8d\xc9\xcb\x6f\x7c\x28",
     .description = "Lists waiting manual posting packs oldest first (at most 16 per page, no text).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_manual_pack", .title = "Show one manual pack", .annotations = DECLARE_READ_ONLY,
     .digest = "\xbd\x1a\x4c\x8e\x68\x1f\x80\x06\xd8\xa7\x80\x62\x5e\xf4\x5f\x83\x77\xdc\xe4\x18\x64\x2c\x1f\x59\x10\x6f\xab\x09\xbd\xa7\x9f\x8d",
     .description = "Returns one manual pack with approved text by blob reference, images, checklist and site name.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32}},"
               "\"required\":[\"pub_id\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_posted", .title = "Record manual post link", .annotations = 0,
     .digest = "\x5f\x15\xbb\xbf\x17\x9e\xab\x4c\x97\xb1\xe8\x85\x4a\x59\x94\x7d\x14\x39\xc0\x4d\x06\x05\xbf\xe1\xd6\x38\xa7\x03\x7c\x1c\x25\x9b",
     .description = "Records the live HTTPS address for a waiting manual pack; repeating the same link changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512},"
               "\"checklist_checked\":{\"type\":\"boolean\"}},"
               "\"required\":[\"pub_id\",\"url\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_skip", .title = "Skip a manual pack", .annotations = 0,
     .digest = "\x99\x4f\xa6\x48\xb4\x78\x28\x52\xe6\x16\x6a\xcf\x86\xe4\xc0\x46\xce\x17\x15\xa3\x30\xe8\x15\xa5\x63\x21\x15\xe4\x7b\xe9\xbc\x3b",
     .description = "Closes a waiting manual pack without posting using reason code 1 to 5.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"close_reason\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":5}},"
               "\"required\":[\"pub_id\",\"close_reason\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_blob", .title = "Fetch leased desk job text blob", .annotations = DECLARE_READ_ONLY,
     .digest = "\xc1\xdb\xe0\x8f\x6d\x87\xe1\x38\xd3\x90\xa2\x6b\x34\xc2\xaf\x91\xe6\xf0\x33\xd9\xe6\x40\x11\xf1\x16\x18\x7c\x78\xfb\x7b\x45\x2b",
     .description = "Returns the approved text blob bytes for the job currently held under a live lease.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1},"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},"
               "\"required\":[\"job_id\",\"lease_seq\",\"hash\"],\"additionalProperties\":false}"},
};
