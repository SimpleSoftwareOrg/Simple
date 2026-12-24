#include "systems/posting/system/src/posting_system_tables.h"

const declare_tool posting_system_ed_tools[POSTING_EDITORIAL_TOOLS] = {
    {.name = "posting_waiting", .title = "List posting items waiting for a person", .annotations = DECLARE_READ_ONLY,
     .description = "Lists draft and stale posts plus failed, unknown and waiting publications oldest first, with resolving actions.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_show", .title = "Show one post", .annotations = DECLARE_READ_ONLY,
     .description = "Shows one post's metadata, content hash, text, images, cuts and publications, and the place it goes to. The "
                    "line \"after approve:\" says what approving does now, when, and what it waits for. For a hand-written post "
                    "the line \"week:\" names events that changed since it was written.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_edit", .title = "Edit a post revision, text inline or as a blob", .annotations = 0,
     .description = "Creates the next post revision from text given inline or as an uploaded blob reference (at most 8192 bytes). "
                    "The text that is online stays until the new one is approved. An approved post that is not online yet cannot "
                    "be edited; the answer names the way. A tab becomes a space and CR LF a line break; any other sign that nobody "
                    "can see is refused with its place.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"text\":{\"type\":\"string\",\"maxLength\":8192},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192}},\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false},"
               "\"images\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_approve", .title = "Approve a draft post", .annotations = 0,
     .description = "Approves one post if the caller holds the approver right and the content hash is the one show printed. When "
                    "the text, the event, the place, a rule or what approving does has changed since, the hash is refused: call "
                    "show again.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_approve_period", .title = "Approve listed posts in a period", .annotations = 0,
     .description = "Approves up to 64 listed (post_id, content_hash) pairs whose events start inside [from_utc, to_utc]. "
                    "The period is that of the events, not of the time the posts go out."
                    " An online post is changed if the channel can. A post that is refused is not approved; on a channel with the "
                    "week's batch the others of its week wait until it is approved or rejected.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_utc\":{\"type\":\"integer\"},\"to_utc\":{\"type\":\"integer\"},"
               "\"items\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}}},\"required\":[\"from_utc\",\"to_utc\",\"items\"],\"additionalProperties\":false}"},
    {.name = "posting_reject", .title = "Reject a draft post", .annotations = 0,
     .description = "Rejects a draft post, or an approved new text that has not gone out while an older message of the post is "
                    "online; that message stays. With an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_withdraw", .title = "Withdraw a post", .annotations = DECLARE_DESTRUCTIVE,
     .description = "Withdraws a post. One that has not gone out does not go out, unless its call has already left; then the "
                    "message arrives and is deleted, or alerts asks a person to delete it. A message that is online is deleted if "
                    "the channel can, else alerts asks a person. A deleted message cannot be brought back. With an optional reason "
                    "code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_schedule", .title = "Schedule or reschedule an approved post", .annotations = 0,
     .description = "Plans when an approved post goes out, or moves a planned one. With post_id alone it takes the time of the "
                    "channel's rhythm. at is a time of the venue, \"YYYY-MM-DD HH:MM\", or \"now\" to send right away. "
                    "due_utc gives the exact UTC second instead of at. The answer names the week day and the venue time.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"at\":{\"type\":\"string\",\"maxLength\":16},"
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_where", .title = "Show where an event is live", .annotations = DECLARE_READ_ONLY,
     .description = "Lists every channel, post state, publication state and live address for one event id.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"event_id\"],\"additionalProperties\":false}"},
    {.name = "posting_setup_show", .title = "Show editorial setup", .annotations = DECLARE_READ_ONLY,
     .description = "Shows editorial settings by section; uses a blob reference when long.",
     .schema = "{\"type\":\"object\",\"properties\":{\"section\":{\"type\":\"string\","
               "\"enum\":[\"all\",\"channels\",\"routes\",\"rules\",\"limits\",\"access\"]}},\"additionalProperties\":false}"},
    {.name = "posting_channel_set", .title = "Set a posting channel", .annotations = 0,
     .description = "Sets channel mode (1-3), enabled state, language count (1-4) and label (a-z0-9_-). While a channel is "
                    "disabled, its posts, corrections and deletions wait; enabling it lets them go; a planned post only within the "
                    "missed limit and before its event begins, later it counts as missed.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"mode\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":3},\"enabled\":{\"type\":\"boolean\"},"
               "\"lang_count\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}},"
               "\"required\":[\"channel\",\"mode\",\"enabled\",\"lang_count\",\"name\"],\"additionalProperties\":false}"},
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
     .description = "Sets a routing slot (1-64) linking events to a channel and lowercase language.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},\"brand\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8},"
               "\"kind_mask\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":15},\"enabled\":{\"type\":\"boolean\"},"
               "\"lang\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2},\"lead_s\":{\"type\":\"integer\",\"minimum\":0},"
               "\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":7}},"
               "\"required\":[\"route_id\",\"channel\",\"brand\",\"kind_mask\",\"enabled\",\"lang\"],\"additionalProperties\":false}"},
    {.name = "posting_route_ids_set", .title = "Set far-side route ids", .annotations = 0,
     .description = "Sets up to 4 non-secret far-side destination ids for a channel or route slot.",
     .schema = "{\"type\":\"object\",\"properties\":{\"route_id\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":64},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"destinations\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"kind\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8},"
               "\"value\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64}},\"required\":[\"kind\",\"value\"],\"additionalProperties\":false}}},"
               "\"required\":[\"route_id\",\"channel\",\"destinations\"],\"additionalProperties\":false}"},
    {.name = "posting_image_base_set", .title = "Set public HTTPS image base", .annotations = 0,
     .description = "Sets a public https:// image base prefix (9-256 bytes) or clears it with an empty string.",
     .schema = "{\"type\":\"object\",\"properties\":{\"base_url\":{\"type\":\"string\",\"maxLength\":256}},"
               "\"required\":[\"base_url\"],\"additionalProperties\":false}"},
    {.name = "posting_limits_set", .title = "Set editorial limits", .annotations = 0,
     .description = "Sets missed_limit_s (60-604800) and or planning_window_days (1-365).",
     .schema = "{\"type\":\"object\",\"properties\":{\"missed_limit_s\":{\"type\":\"integer\",\"minimum\":60,\"maximum\":604800},"
               "\"planning_window_days\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":365}},\"additionalProperties\":false}"},
    {.name = "posting_editors_set", .title = "Set editorial role", .annotations = 0,
     .description = "Sets a person's editorial role (0 none, 1 reader, 2 editor).",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"role\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2}},\"required\":[\"person\",\"role\"],\"additionalProperties\":false}"},
    {.name = "posting_approvers_set", .title = "Set post approver right", .annotations = 0,
     .description = "Enables or disables a person's right to approve posting drafts.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"person\",\"enabled\"],\"additionalProperties\":false}"},
    {.name = "posting_rule_set", .title = "Set or remove editorial rules", .annotations = 0,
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
     .description = "Lists open posting alerts newest first with kind, subject, reason, times, count and resolving action.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_waiting_all", .title = "Summarize everything waiting for a person", .annotations = DECLARE_READ_ONLY,
     .description = "Summarizes counts, oldest age and resolving action for drafts, waiting publications, "
                    "unknowns, manual packs, desk stops and halted channels, with per-site open stops.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}"},
    {.name = "posting_clear", .title = "Clear an open desk stop", .annotations = 0,
     .description = "Closes the open desk stop for one site and stop reason after a person handled it at the console.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"site_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535},"
               "\"stop_reason\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":11}},"
               "\"required\":[\"site_id\",\"stop_reason\"],\"additionalProperties\":false}"},
    {.name = "posting_compose", .title = "Compose a draft post from text", .annotations = 0,
     .description = "Creates a draft post from the given text and, with image_url, one finished picture; one key makes one post. "
                    "With only post_id and image_url it replaces that post's picture."
                    " A tab becomes a space and CR LF a line break; any other sign that nobody can see is refused with its place. "
                    "The answer names the days whose events are watched for this post.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"key\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64,\"pattern\":\"^[a-z0-9-]{1,64}$\"},"
               "\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"lang\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":2},"
               "\"brand\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8},"
               "\"start_utc\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":7258031999},"
               "\"text\":{\"type\":\"string\",\"maxLength\":8192},"
               "\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"image_url\":{\"type\":\"string\",\"maxLength\":256}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_resolve", .title = "Settle a post whose answer was lost", .annotations = 0,
     .description = "Settles a publication whose channel answer was lost. With only pub_id it changes nothing and says how to check."
                    " After the look: outcome online records it as live (message or url makes it possible to change and delete it),"
                    " send_again sends it once more, not_online closes it."
                    " not_online also settles a message that a person deleted by hand while a new text waits, where Simple can "
                    "neither change nor delete it. That does not work for a message number typed by hand, nor once a correction of "
                    "that message has been handed over: withdraw the post first.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"outcome\":{\"type\":\"string\",\"enum\":[\"online\",\"send_again\",\"not_online\"]},"
               "\"message\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":128},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"pub_id\"],\"additionalProperties\":false}"},
};

const declare_tool posting_system_as_tools[POSTING_ASSIST_TOOLS] = {
    {.name = "posting_desk_claim", .title = "Claim the next desk job", .annotations = 0,
     .description = "Claims the next due desk job for the authorized desk identity, returning content by reference.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}"},
    {.name = "posting_desk_report", .title = "Report a desk job result", .annotations = 0,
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
     .description = "Extends the lease of the job held by the authorized desk identity.",
     .schema = "{\"type\":\"object\",\"properties\":{\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1}},\"required\":[\"job_id\",\"lease_seq\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_setup_show", .title = "Show desk setup", .annotations = DECLARE_READ_ONLY,
     .description = "Shows desk callers, lease minutes, site ids and configured playbooks.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_desk_caller_set", .title = "Set desk caller", .annotations = 0,
     .description = "Enables or disables a desk caller id (person >= 1, max 16 active).",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},"
               "\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"person\",\"enabled\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_site_set", .title = "Set desk site mapping", .annotations = 0,
     .description = "Sets channel (1-16), site_id (1-65535) and flags (0-3) for desk publishing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"site_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535},\"flags\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":3}},"
               "\"required\":[\"channel\",\"site_id\",\"flags\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_lease_set", .title = "Set desk lease minutes", .annotations = 0,
     .description = "Sets the desk worker job lease length between 1 and 120 minutes.",
     .schema = "{\"type\":\"object\",\"properties\":{\"lease_minutes\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":120}},"
               "\"required\":[\"lease_minutes\"],\"additionalProperties\":false}"},
    {.name = "posting_playbook_set", .title = "Set channel playbook", .annotations = 0,
     .description = "Sets a channel's playbook name ([a-z][a-z0-9_]*, 1-32 bytes) and non-zero 64-hex SHA-256 hash.",
     .schema = "{\"type\":\"object\",\"properties\":{\"channel\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
               "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32},"
               "\"playbook_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},"
               "\"required\":[\"channel\",\"name\",\"playbook_hash\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_list", .title = "List waiting manual packs", .annotations = DECLARE_READ_ONLY,
     .description = "Lists waiting manual posting packs oldest first (at most 16 per page, no text).",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},"
               "\"additionalProperties\":false}"},
    {.name = "posting_manual_pack", .title = "Show one manual pack", .annotations = DECLARE_READ_ONLY,
     .description = "Returns one manual pack with approved text by blob reference, images, checklist and site name.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32}},"
               "\"required\":[\"pub_id\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_posted", .title = "Record manual post link", .annotations = 0,
     .description = "Records the live HTTPS address for a waiting manual pack; repeating the same link changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"url\":{\"type\":\"string\",\"maxLength\":512},"
               "\"checklist_checked\":{\"type\":\"boolean\"}},"
               "\"required\":[\"pub_id\",\"url\"],\"additionalProperties\":false}"},
    {.name = "posting_manual_skip", .title = "Skip a manual pack", .annotations = 0,
     .description = "Closes a waiting manual pack without posting using reason code 1 to 5.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"pub_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"close_reason\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":5}},"
               "\"required\":[\"pub_id\",\"close_reason\"],\"additionalProperties\":false}"},
    {.name = "posting_desk_blob", .title = "Fetch leased desk job text blob", .annotations = DECLARE_READ_ONLY,
     .description = "Returns the approved text blob bytes for the job currently held under a live lease.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"job_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"lease_seq\":{\"type\":\"integer\",\"minimum\":1},"
               "\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},"
               "\"required\":[\"job_id\",\"lease_seq\",\"hash\"],\"additionalProperties\":false}"},
};
