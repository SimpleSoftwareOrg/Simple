#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

enum {
    POSTING_FAMILY_INDEX = 20,
    POSTING_ACTION_INDEX = 161,
    POSTING_ACTION_COUNT = 39,
    POSTING_COMPOSE_INDEX = 225,
    POSTING_KEYS_INDEX = 226,
    CONTENT_PREV_INDEX = 160,
    POSTING_BIND_INDEX = 6,
    POSTING_SERVE_INSTANCE = 1
};

static const declare_action posting_expected[POSTING_ACTION_COUNT] = {
    {.family = "posting", .name = "waiting", .tool = "posting_waiting",
     .summary = "List posts and publications waiting for a person, oldest first."},
    {.family = "posting", .name = "show", .tool = "posting_show",
     .summary = "Show one post's metadata, text blob reference, hash, cuts and publications."},
    {.family = "posting", .name = "edit", .tool = "posting_edit",
     .summary = "Create a new post revision from inline text or an uploaded text blob."},
    {.family = "posting", .name = "approve", .tool = "posting_approve",
     .summary = "Approve one draft post matching the content hash the caller saw."},
    {.family = "posting", .name = "approve_period", .tool = "posting_approve_period",
     .summary = "Approve listed draft posts in a UTC period whose hashes still match."},
    {.family = "posting", .name = "reject", .tool = "posting_reject",
     .summary = "Reject a draft post with an optional reason code and short note."},
    {.family = "posting", .name = "withdraw", .tool = "posting_withdraw",
     .summary = "Withdraw a post before publication with an optional reason code and note."},
    {.family = "posting", .name = "schedule", .tool = "posting_schedule",
     .summary = "Plan or move an approved post: by the channel's rhythm, at a venue time, or now."},
    {.family = "posting", .name = "where", .tool = "posting_where",
     .summary = "Show every channel, publication state and live address for an event."},
    {.family = "posting", .name = "desk_claim", .tool = "posting_desk_claim",
     .summary = "Claim the next due desk job, or return the job currently held by this desk."},
    {.family = "posting", .name = "desk_report", .tool = "posting_desk_report",
     .summary = "Report the outcome and evidence hashes of the leased desk job."},
    {.family = "posting", .name = "desk_renew", .tool = "posting_desk_renew",
     .summary = "Extend the lease deadline of the desk job currently held by this desk."},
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
     .summary = "Set timezone, cadence, quiet date, term, slot, week batch, story, draft form or picture prefix rules."},
    {.family = "posting", .name = "chan_setup_show", .tool = "posting_chan_setup_show",
     .summary = "Show channel switch, readiness, halt state and watch policy without secrets."},
    {.family = "posting", .name = "switch_set", .tool = "posting_switch_set",
     .summary = "Turn a channel's publish switch on (when ready and cut over) or off."},
    {.family = "posting", .name = "watch_set", .tool = "posting_watch_set",
     .summary = "Set the channel watch policy or a publication watch_until override."},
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
    {.family = "posting", .name = "manual_list", .tool = "posting_manual_list",
     .summary = "List waiting manual posting packs oldest first without post text."},
    {.family = "posting", .name = "manual_pack", .tool = "posting_manual_pack",
     .summary = "Show one manual pack with its text, character limits, images, checklist and due time."},
    {.family = "posting", .name = "manual_posted", .tool = "posting_manual_posted",
     .summary = "Record the live HTTPS address of a manually posted publication."},
    {.family = "posting", .name = "manual_skip", .tool = "posting_manual_skip",
     .summary = "Close a waiting manual pack without posting, with a reason code."},
    {.family = "posting", .name = "desk_blob", .tool = "posting_desk_blob",
     .summary = "Fetch the approved text blob of the desk job held under a live lease."},
    {.family = "posting", .name = "alerts", .tool = "posting_alerts",
     .summary = "List open posting alerts newest first with kind, subject, reason, times and resolving action."},
    {.family = "posting", .name = "waiting_all", .tool = "posting_waiting_all",
     .summary = "Summarize counts, oldest age and resolving action for everything waiting for a person."},
    {.family = "posting", .name = "status", .tool = "posting_status",
     .summary = "Show each channel's mode, switch, halt reason, last success and last failure."},
    {.family = "posting", .name = "clear", .tool = "posting_clear",
     .summary = "Clear an open desk stop for a site and reason after handling it at the console."},
};

static void front_posting_rows_family_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[POSTING_FAMILY_INDEX];
    CHECK_EQ_STR(test, front_table.families[POSTING_FAMILY_INDEX - 1u].name, "cases");
    CHECK_EQ_STR(test, family->name, "posting");
    CHECK_EQ_STR(test, family->title, "Posting");
    CHECK_EQ_STR(test, family->summary,
                 "Review, edit, approve, schedule, reject, withdraw and track venue event posts.");
    CHECK_EQ_U64(test, family->order, POSTING_FAMILY_INDEX);
}

static void front_posting_rows_actions_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_ACTION_INDEX, CONTENT_PREV_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[CONTENT_PREV_INDEX].tool, "get_event_content");
    for (uint32_t index = 0; index < POSTING_ACTION_COUNT; index++) {
        const declare_action *action = &front_table.actions[POSTING_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, posting_expected[index].family);
        CHECK_EQ_STR(test, action->name, posting_expected[index].name);
        CHECK_EQ_STR(test, action->summary, posting_expected[index].summary);
        CHECK_EQ_STR(test, action->tool, posting_expected[index].tool);
    }
}

static void front_posting_rows_compose_follows_the_inbox(ctest_t *test) {
    const declare_action *action = &front_table.actions[POSTING_COMPOSE_INDEX];
    CHECK_EQ_STR(test, front_table.actions[POSTING_COMPOSE_INDEX - 1u].tool, "inbox_caller_remove");
    CHECK_EQ_STR(test, action->family, "posting");
    CHECK_EQ_STR(test, action->name, "compose");
    CHECK_EQ_STR(test, action->summary,
                 "Create a draft post from given text, tied to no calendar event; one key makes one post.");
    CHECK_EQ_STR(test, action->tool, "posting_compose");
}

static void front_posting_rows_keys_follows_compose(ctest_t *test) {
    const declare_action *action = &front_table.actions[POSTING_KEYS_INDEX];
    CHECK_EQ_STR(test, front_table.actions[POSTING_KEYS_INDEX - 1u].tool, "posting_compose");
    CHECK_EQ_STR(test, action->family, "posting");
    CHECK_EQ_STR(test, action->name, "keys");
    CHECK_EQ_STR(test, action->summary,
                 "Show which outside-service keys are set and the page to enter them; never write a key in the chat.");
    CHECK_EQ_STR(test, action->tool, "posting_keys");
}

static void front_posting_rows_resolve_follows_keys(ctest_t *test) {
    const declare_action *action = &front_table.actions[POSTING_KEYS_INDEX + 1u];
    CHECK_EQ_STR(test, action->family, "posting");
    CHECK_EQ_STR(test, action->name, "resolve");
    CHECK_EQ_STR(test, action->tool, "posting_resolve");
    CHECK_EQ_STR(test, action->summary, "Settle a post whose channel answer was lost, after a look at the channel: online, send_again or not_online.");
}

static void front_posting_rows_money_set_income_follows_resolve(ctest_t *test) {
    const declare_action *action = &front_table.actions[POSTING_KEYS_INDEX + 2u];
    CHECK_EQ_U64(test, front_table.action_count, POSTING_KEYS_INDEX + 21u);
    CHECK_EQ_STR(test, action->family, "money");
    CHECK_EQ_STR(test, action->name, "set_income");
    CHECK_EQ_STR(test, action->tool, "set_night_income");
    CHECK_EQ_STR(test, action->summary, "Set bar, door and visitors of one past night that has no point-of-sale receipts.");
}

static void front_posting_rows_bind_pinned(ctest_t *test) {
    const ev_instance *serve = &front_system.subsystems[0].instances[POSTING_SERVE_INSTANCE];
    CHECK_EQ_U64(test, FRONT_SERVE_BINDS, POSTING_BIND_INDEX + 3u);
    CHECK_EQ_U64(test, serve->bind_count, FRONT_SERVE_BINDS + FRONT_BLOB_BINDS);
    if (serve->bind_count <= POSTING_BIND_INDEX) return;
    CHECK_EQ_U64(test, serve->binds[POSTING_BIND_INDEX].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + 6u);
    CHECK_EQ_U64(test, serve->binds[POSTING_BIND_INDEX].kind, MCP_CALL_REQUEST_7);
}

static void front_posting_rows_totals_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, 23);
    CHECK_EQ_U64(test, FRONT_ACTIONS, 247);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_posting_rows",
            {"family_pinned", front_posting_rows_family_pinned},
            {"actions_pinned", front_posting_rows_actions_pinned},
            {"compose_follows_the_inbox", front_posting_rows_compose_follows_the_inbox},
            {"keys_follows_compose", front_posting_rows_keys_follows_compose},
            {"resolve_follows_keys", front_posting_rows_resolve_follows_keys},
            {"money_set_income_follows_resolve", front_posting_rows_money_set_income_follows_resolve},
            {"bind_pinned", front_posting_rows_bind_pinned},
            {"totals_pinned", front_posting_rows_totals_pinned})
