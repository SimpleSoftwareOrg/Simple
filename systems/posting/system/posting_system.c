#include "systems/posting/system/posting_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/assist/manual/manual.h"
#include "systems/posting/assist/manual_ask/manual_ask.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/channels/facebook/facebook.h"
#include "systems/posting/channels/gbp/gbp.h"
#include "systems/posting/channels/instagram/instagram.h"
#include "systems/posting/channels/telegram/telegram.h"
#include "systems/posting/channels/viber/viber_parse.h"
#include "systems/posting/channels/viber/viber_request.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static posting_content_state posting_content_shared_state;
static posts_state posting_posts_state;
static publications_state posting_publications_state;
static pub_marks_state posting_pub_marks_state;
static schedule_state posting_schedule_state;
static editorial_rules_state posting_rules_state;
static drafting_state posting_drafting_state;
static posting_ask_state posting_tool_ask_state;
static posting_alerts_state posting_alerts_instance_state;
static posting_setup_state posting_editorial_setup_state;
static declare_state posting_editorial_declare_state;
static call_state posting_editorial_call_state;
static chan_sync_state posting_chan_sync_state;
static chan_watch_state posting_chan_watch_state;
static outcall_state posting_outcall_state;
static telegram_state posting_telegram_state;
static viber_state posting_viber_state;
static facebook_state posting_facebook_state;
static instagram_state posting_instagram_state;
static gbp_state posting_gbp_state;
static chan_setup_state posting_channels_setup_state;
static declare_state posting_channels_declare_state;
static call_state posting_channels_call_state;
static desk_jobs_state posting_desk_jobs_state;
static manual_state posting_manual_state;
static desk_ask_state posting_desk_ask_state;
static manual_ask_state posting_manual_ask_state;
static desk_setup_state posting_assist_setup_state;
static declare_state posting_assist_declare_state;
static call_state posting_assist_call_state;

static const outcall_state posting_outcall_initial = {.blobs = {.system = POSTING_SYSTEM_NUMBER}};

static const declare_tool posting_ed_tools[POSTING_EDITORIAL_TOOLS] = {
    {.name = "posting_waiting", .title = "List posting items waiting for a person", .annotations = DECLARE_READ_ONLY,
     .description = "Lists draft and stale posts plus failed, unknown and waiting publications oldest first, with resolving actions.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6144},"
               "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16}},\"additionalProperties\":false}"},
    {.name = "posting_show", .title = "Show one post", .annotations = DECLARE_READ_ONLY,
     .description = "Shows one post's metadata, content hash, text by blob reference, images, cuts and publications.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_edit", .title = "Edit a post revision from a blob", .annotations = 0,
     .description = "Creates the next post revision from an uploaded text blob reference (at most 8192 bytes). Inline text is refused.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"text_blob\":{\"type\":\"object\",\"properties\":{\"hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64},"
               "\"bytes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192}},\"required\":[\"hash\",\"bytes\"],\"additionalProperties\":false},"
               "\"images\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":32}}},"
               "\"required\":[\"post_id\",\"text_blob\"],\"additionalProperties\":false}"},
    {.name = "posting_approve", .title = "Approve a draft post", .annotations = 0,
     .description = "Approves one draft post if the caller holds the approver right and the content hash matches.",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}"},
    {.name = "posting_approve_period", .title = "Approve listed posts in a period", .annotations = 0,
     .description = "Approves up to 64 listed (post_id, content_hash) pairs whose events start inside [from_utc, to_utc].",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_utc\":{\"type\":\"integer\"},\"to_utc\":{\"type\":\"integer\"},"
               "\"items\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\",\"properties\":{"
               "\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32},"
               "\"content_hash\":{\"type\":\"string\",\"minLength\":64,\"maxLength\":64}},\"required\":[\"post_id\",\"content_hash\"],"
               "\"additionalProperties\":false}}},\"required\":[\"from_utc\",\"to_utc\",\"items\"],\"additionalProperties\":false}"},
    {.name = "posting_reject", .title = "Reject a draft post", .annotations = 0,
     .description = "Rejects a draft post with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_withdraw", .title = "Withdraw a post", .annotations = DECLARE_DESTRUCTIVE,
     .description = "Withdraws a post before publication with an optional reason code (1 to 4) and note (at most 512 bytes).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"reason_code\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4},\"note\":{\"type\":\"string\",\"maxLength\":512}},"
               "\"required\":[\"post_id\"],\"additionalProperties\":false}"},
    {.name = "posting_schedule", .title = "Schedule or reschedule an approved post", .annotations = 0,
     .description = "Schedules an approved post or reschedules a scheduled post at due_utc (UTC seconds).",
     .schema = "{\"type\":\"object\",\"properties\":{\"post_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"},"
               "\"due_utc\":{\"type\":\"integer\"}},\"required\":[\"post_id\",\"due_utc\"],\"additionalProperties\":false}"},
    {.name = "posting_where", .title = "Show where an event is live", .annotations = DECLARE_READ_ONLY,
     .description = "Lists every channel, post state, publication state and live address for one event id.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"minLength\":32,\"maxLength\":32,"
               "\"pattern\":\"^[0-9a-f]{32}$\"}},\"required\":[\"event_id\"],\"additionalProperties\":false}"},
    {.name = "posting_setup_show", .title = "Show editorial setup", .annotations = DECLARE_READ_ONLY,
     .description = "Shows editorial settings by section; uses a blob reference when long.",
     .schema = "{\"type\":\"object\",\"properties\":{\"section\":{\"type\":\"string\","
               "\"enum\":[\"all\",\"channels\",\"routes\",\"rules\",\"limits\",\"access\"]}},\"additionalProperties\":false}"},
    {.name = "posting_channel_set", .title = "Set a posting channel", .annotations = 0,
     .description = "Sets channel mode (1-3), enabled state, language count (1-4) and label (a-z0-9_-).",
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
     .description = "Sets zone, cadence, quiet date, restricted term or slot rules.",
     .schema = "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\","
               "\"enum\":[\"zone\",\"cadence\",\"quiet_date_add\",\"quiet_date_remove\",\"term_add\",\"term_remove\",\"slot_set\",\"slot_remove\"]},"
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
               "\"order_rank\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":16},\"local_day\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":84005},"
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
};

static const declare_tool posting_as_tools[POSTING_ASSIST_TOOLS] = {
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

const declare_table posting_editorial_tools_table = {
    .tools = posting_ed_tools, .tool_count = POSTING_EDITORIAL_TOOLS};

const declare_table posting_channels_tools_table = {
    .tools = chan_setup_tool_rows, .tool_count = POSTING_CHANNELS_TOOLS};

const declare_table posting_assist_tools_table = {
    .tools = posting_as_tools, .tool_count = POSTING_ASSIST_TOOLS};

static const declare_state posting_editorial_declare_initial = {
    .table = {.tools = posting_ed_tools, .tool_count = POSTING_EDITORIAL_TOOLS},
    .progress = {.own = {.system = POSTING_SYSTEM_NUMBER, .slot = POSTING_EDITORIAL_SLOT}},
};

static const declare_state posting_channels_declare_initial = {
    .table = {.tools = chan_setup_tool_rows, .tool_count = POSTING_CHANNELS_TOOLS},
    .progress = {.own = {.system = POSTING_SYSTEM_NUMBER, .slot = POSTING_CHANNELS_SLOT}},
};

static const declare_state posting_assist_declare_initial = {
    .table = {.tools = posting_as_tools, .tool_count = POSTING_ASSIST_TOOLS},
    .progress = {.own = {.system = POSTING_SYSTEM_NUMBER, .slot = POSTING_ASSIST_SLOT}},
};

static const ev_bind posting_pub_binds[] = {
    {0, CHANNELS_STARTED}, {1, CHANNELS_ENDED}, {2, CHANNELS_ALERT}, {3, CHANNELS_REFUSAL_TEXT},
    {4, ASSIST_JOB_OPENED}, {5, ASSIST_JOB_CLAIMED}, {6, ASSIST_LEASE_EXPIRED}, {7, ASSIST_JOB_REPORTED},
    {8, ASSIST_MANUAL_OPENED}, {9, ASSIST_MANUAL_LINK_RECORDED}, {10, ASSIST_MANUAL_CLOSED},
};

static const ev_bind posting_sync_binds[] = {
    {0, EDITORIAL_PUB_DUE}, {1, EDITORIAL_CHANNEL_DESC}, {2, EDITORIAL_CHANNEL_SET},
};

static const ev_bind posting_watch_binds[] = {
    {0, EDITORIAL_PUB_LIVE}, {1, EDITORIAL_PUB_FAILED}, {2, EDITORIAL_POST_WITHDRAWN},
    {3, EDITORIAL_PUB_DUE}, {4, EDITORIAL_CHANNEL_DESC}, {5, EDITORIAL_CHANNEL_SET},
};

static const ev_bind posting_assist_binds[] = {{0, EDITORIAL_PUB_DUE}};

static const ev_bind posting_manual_ask_binds[] = {
    {0, EDITORIAL_POSTING_EDITOR_SET},
    {1, EDITORIAL_POSTING_APPROVER_SET},
    {2, EDITORIAL_CHANNEL_SET},
    {3, EDITORIAL_CHANNEL_DESC},
};

static const ev_bind posting_alerts_binds[] = {
    {0, CHANNELS_SWITCH_SET}, {1, CHANNELS_ALERT}, {2, CHANNELS_ENDED}, {3, CHANNELS_CONFIRMED},
    {4, ASSIST_MANUAL_OPENED}, {5, ASSIST_MANUAL_ALERTED}, {6, ASSIST_MANUAL_LINK_RECORDED},
    {7, ASSIST_MANUAL_CLOSED}, {8, ASSIST_JOB_OPENED}, {9, ASSIST_JOB_REPORTED}, {10, ASSIST_LEASE_EXPIRED},
    {11, ASSIST_DESK_SITE_SET},
};

static const ev_instance posting_shared[POSTING_SHARED_INSTANCES] = {
    {.module = &posting_content_module, .state = &posting_content_shared_state,
     .state_bytes = sizeof posting_content_shared_state},
};

static const ev_instance posting_editorial_instances[POSTING_EDITORIAL_INSTANCES] = {
    {.module = &posts_module, .state = &posting_posts_state, .state_bytes = sizeof posting_posts_state},
    {.module = &publications_module, .state = &posting_publications_state,
     .state_bytes = sizeof posting_publications_state, .binds = posting_pub_binds, .bind_count = 11},
    {.module = &schedule_module, .state = &posting_schedule_state, .state_bytes = sizeof posting_schedule_state},
    {.module = &editorial_rules_module, .state = &posting_rules_state, .state_bytes = sizeof posting_rules_state},
    {.module = &drafting_module, .state = &posting_drafting_state, .state_bytes = sizeof posting_drafting_state},
    {.module = &posting_ask_module, .state = &posting_tool_ask_state, .state_bytes = sizeof posting_tool_ask_state},
    {.module = &posting_alerts_module, .state = &posting_alerts_instance_state,
     .state_bytes = sizeof posting_alerts_instance_state, .binds = posting_alerts_binds, .bind_count = 12},
    {.module = &posting_view_module},
    {.module = &declare_module, .state = &posting_editorial_declare_state,
     .initial = &posting_editorial_declare_initial, .state_bytes = sizeof posting_editorial_declare_state},
    {.module = &call_7_module, .state = &posting_editorial_call_state, .state_bytes = sizeof posting_editorial_call_state},
    {.module = &posting_setup_module, .state = &posting_editorial_setup_state,
     .state_bytes = sizeof posting_editorial_setup_state},
    {.module = &pub_marks_module, .state = &posting_pub_marks_state,
     .state_bytes = sizeof posting_pub_marks_state},
};

static const ev_instance posting_channels_instances[POSTING_CHANNELS_INSTANCES] = {
    {.module = &chan_sync_module, .state = &posting_chan_sync_state, .state_bytes = sizeof posting_chan_sync_state,
     .binds = posting_sync_binds, .bind_count = 3},
    {.module = &chan_watch_module, .state = &posting_chan_watch_state, .state_bytes = sizeof posting_chan_watch_state,
     .binds = posting_watch_binds, .bind_count = 6},
    {.module = &outcall_module, .state = &posting_outcall_state, .initial = &posting_outcall_initial,
     .state_bytes = sizeof posting_outcall_state},
    {.module = &telegram_module, .state = &posting_telegram_state, .state_bytes = sizeof posting_telegram_state},
    {.module = &viber_module},
    {.module = &viber_2_module, .state = &posting_viber_state, .state_bytes = sizeof posting_viber_state},
    {.module = &facebook_module, .state = &posting_facebook_state, .state_bytes = sizeof posting_facebook_state},
    {.module = &instagram_module},
    {.module = &instagram_2_module, .state = &posting_instagram_state, .state_bytes = sizeof posting_instagram_state},
    {.module = &gbp_module, .state = &posting_gbp_state, .state_bytes = sizeof posting_gbp_state},
    {.module = &chan_setup_module, .state = &posting_channels_setup_state,
     .state_bytes = sizeof posting_channels_setup_state},
    {.module = &declare_module, .state = &posting_channels_declare_state,
     .initial = &posting_channels_declare_initial, .state_bytes = sizeof posting_channels_declare_state},
    {.module = &call_7_module, .state = &posting_channels_call_state, .state_bytes = sizeof posting_channels_call_state},
};

static const ev_instance posting_assist_instances[POSTING_ASSIST_INSTANCES] = {
    {.module = &desk_jobs_module, .state = &posting_desk_jobs_state, .state_bytes = sizeof posting_desk_jobs_state,
     .binds = posting_assist_binds, .bind_count = 1},
    {.module = &manual_module, .state = &posting_manual_state, .state_bytes = sizeof posting_manual_state,
     .binds = posting_assist_binds, .bind_count = 1},
    {.module = &desk_ask_module, .state = &posting_desk_ask_state, .state_bytes = sizeof posting_desk_ask_state},
    {.module = &declare_module, .state = &posting_assist_declare_state,
     .initial = &posting_assist_declare_initial, .state_bytes = sizeof posting_assist_declare_state},
    {.module = &call_7_module, .state = &posting_assist_call_state, .state_bytes = sizeof posting_assist_call_state},
    {.module = &desk_setup_module, .state = &posting_assist_setup_state,
     .state_bytes = sizeof posting_assist_setup_state},
    {.module = &manual_ask_module, .state = &posting_manual_ask_state,
     .state_bytes = sizeof posting_manual_ask_state, .binds = posting_manual_ask_binds, .bind_count = 4},
};

static const ev_subsystem posting_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = posting_editorial_instances,
     .instance_count = POSTING_EDITORIAL_INSTANCES},
    {.name = "channels", .catalog = &channels_catalog, .instances = posting_channels_instances,
     .instance_count = POSTING_CHANNELS_INSTANCES},
    {.name = "assist", .catalog = &assist_catalog, .instances = posting_assist_instances,
     .instance_count = POSTING_ASSIST_INSTANCES},
};

static const ev_kind_ref posting_inputs[] = {
    {EDITORIAL_CLOCK_TICK, &clock_tick_entry},
    {EDITORIAL_DRAFT_WANTED, &editorial_draft_wanted_entry},
    {EDITORIAL_EDIT_WANTED, &editorial_edit_wanted_entry},
    {EDITORIAL_APPROVE_WANTED, &editorial_approve_wanted_entry},
    {EDITORIAL_REJECT_WANTED, &editorial_reject_wanted_entry},
    {EDITORIAL_WITHDRAW_WANTED, &editorial_withdraw_wanted_entry},
    {EDITORIAL_STALE_WANTED, &editorial_stale_wanted_entry},
    {EDITORIAL_SCHEDULE_WANTED, &editorial_schedule_wanted_entry},
    {EDITORIAL_PUB_DUE_WANTED, &editorial_pub_due_wanted_entry},
    {EDITORIAL_PUB_FLIGHT_REPORT, &editorial_pub_flight_report_entry},
    {EDITORIAL_PUB_LIVE_REPORT, &editorial_pub_live_report_entry},
    {EDITORIAL_PUB_FAILED_REPORT, &editorial_pub_failed_report_entry},
    {EDITORIAL_PUB_UNKNOWN_REPORT, &editorial_pub_unknown_report_entry},
    {EDITORIAL_PUB_WAIT_REPORT, &editorial_pub_wait_report_entry},
    {EDITORIAL_RULE_ZONE_SET, &editorial_rule_zone_set_entry},
    {EDITORIAL_RULE_CADENCE_SET, &editorial_rule_cadence_set_entry},
    {EDITORIAL_RULE_QUIET_DATE_SET, &editorial_rule_quiet_date_set_entry},
    {EDITORIAL_RULE_QUIET_DATE_REMOVED, &editorial_rule_quiet_date_removed_entry},
    {EDITORIAL_RULE_TERM_ADDED, &editorial_rule_term_added_entry},
    {EDITORIAL_RULE_TERM_REMOVED, &editorial_rule_term_removed_entry},
    {EDITORIAL_RULE_SLOT_SET, &editorial_rule_slot_set_entry},
    {EDITORIAL_RULE_SLOT_REMOVED, &editorial_rule_slot_removed_entry},
    {EDITORIAL_CHANNEL_SET, &editorial_channel_set_entry},
    {EDITORIAL_CHANNEL_DESC, &editorial_channel_desc_entry},
    {EDITORIAL_ROUTE_SET, &editorial_route_set_entry},
    {EDITORIAL_ROUTE_IDS_SET, &editorial_route_ids_set_entry},
    {EDITORIAL_IMAGE_BASE_SET, &editorial_image_base_set_entry},
    {EDITORIAL_PLANNING_WINDOW_SET, &editorial_planning_window_set_entry},
    {EDITORIAL_MISSED_LIMIT_SET, &editorial_missed_limit_set_entry},
    {EDITORIAL_POSTING_APPROVER_SET, &editorial_posting_approver_set_entry},
    {EDITORIAL_POSTING_EDITOR_SET, &editorial_posting_editor_set_entry},
    {EDITORIAL_IO_BLOB_STORED, &io_blob_stored_entry},
    {CHANNELS_CLOCK_TICK, &clock_tick_entry},
    {CHANNELS_SWITCH_SET, &channels_switch_set_entry},
    {CHANNELS_OUTCALL_ANSWERED, &outcall_answered_entry},
    {CHANNELS_IO_BLOB_STORED, &io_blob_stored_entry},
    {CHANNELS_WATCH_CONFIG, &channels_watch_config_entry},
    {CHANNELS_WATCH_UNTIL_SET, &channels_watch_until_set_entry},
    {ASSIST_PLAYBOOK_SET, &assist_playbook_set_entry},
    {ASSIST_JOB_CLAIMED, &assist_job_claimed_entry},
    {ASSIST_LEASE_EXPIRED, &assist_lease_expired_entry},
    {ASSIST_JOB_REPORTED, &assist_job_reported_entry},
    {ASSIST_MANUAL_LINK_RECORDED, &assist_manual_link_recorded_entry},
    {ASSIST_MANUAL_CLOSED, &assist_manual_closed_entry},
    {ASSIST_CLOCK_TICK, &clock_tick_entry},
    {ASSIST_DESK_CALLER_SET, &assist_desk_caller_set_entry},
    {ASSIST_DESK_SITE_SET, &assist_desk_site_set_entry},
    {ASSIST_DESK_LEASE_MINUTES_SET, &assist_desk_lease_minutes_set_entry},
    {ASSIST_IO_BLOB_STORED, &io_blob_stored_entry},
};

static const ev_kind_ref posting_outlets[] = {
    {EDITORIAL_CLOCK_WAKE, &clock_wake_entry},
    {CHANNELS_CLOCK_WAKE, &clock_wake_entry},
    {CHANNELS_OUTCALL_REQUEST, &outcall_request_entry},
    {ASSIST_CLOCK_WAKE, &clock_wake_entry},
    {EDITORIAL_IO_BLOB_PART, &io_blob_part_entry},
    {EDITORIAL_IO_BLOB_CLOSE, &io_blob_close_entry},
    {ASSIST_IO_BLOB_PART, &io_blob_part_entry},
    {ASSIST_IO_BLOB_CLOSE, &io_blob_close_entry},
};

const ev_system posting_system = {
    .name = "posting",
    .subsystems = posting_subsystems,
    .subsystem_count = 3,
    .foreign = &posting_foreign,
    .shared = posting_shared,
    .shared_count = POSTING_SHARED_INSTANCES,
    .inputs = posting_inputs,
    .input_count = sizeof posting_inputs / sizeof posting_inputs[0],
    .outlets = posting_outlets,
    .outlet_count = sizeof posting_outlets / sizeof posting_outlets[0],
    .step_bytes = POSTING_STEP_BYTES,
    .inbox_bytes = POSTING_INBOX_BYTES,
    .inbox_inputs = POSTING_INBOX_INPUTS,
};
