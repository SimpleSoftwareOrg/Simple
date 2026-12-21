#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

enum {
    INBOX_FAMILY_INDEX = 21,
    INBOX_ACTION_INDEX = 200,
    INBOX_ACTION_COUNT = 25,
    INBOX_BIND_INDEX = 7,
    INBOX_SERVE_INSTANCE = 1
};

static const char *const inbox_tools[INBOX_ACTION_COUNT] = {
    "inbox_waiting", "inbox_get", "inbox_seen", "inbox_dismiss", "inbox_reply_draft",
    "inbox_reply_draft_model", "inbox_reply_rewrite", "inbox_reply_approve", "inbox_reply_withdraw",
    "inbox_reply_resolve", "inbox_audit", "inbox_settings", "inbox_access_grant", "inbox_access_revoke",
    "inbox_window_set", "inbox_retention_set", "inbox_erase_thread", "inbox_link_thread_person",
    "inbox_unlink_thread_person", "inbox_submit", "inbox_known", "inbox_source_settings",
    "inbox_source_set", "inbox_caller_add", "inbox_caller_remove"
};

static const char *const inbox_actions[INBOX_ACTION_COUNT] = {
    "waiting", "get", "seen", "dismiss", "reply_draft", "reply_draft_model", "reply_rewrite", "reply_approve",
    "reply_withdraw", "reply_resolve", "audit", "settings", "access_grant", "access_revoke", "window_set",
    "retention_set", "erase_thread", "link_thread_person", "unlink_thread_person", "submit", "known",
    "source_settings", "source_set", "caller_add", "caller_remove"
};

static void front_inbox_rows_family_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[INBOX_FAMILY_INDEX];
    CHECK_EQ_STR(test, front_table.families[INBOX_FAMILY_INDEX - 1u].name, "posting");
    CHECK_EQ_STR(test, family->name, "inbox");
    CHECK_EQ_STR(test, family->title, "Inbox");
    CHECK_EQ_U64(test, family->order, INBOX_FAMILY_INDEX);
}

static void front_inbox_rows_actions_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, front_table.actions[INBOX_ACTION_INDEX - 1u].tool, "posting_clear");
    for (uint32_t index = 0; index < INBOX_ACTION_COUNT; index++) {
        const declare_action *action = &front_table.actions[INBOX_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, "inbox");
        CHECK_EQ_STR(test, action->name, inbox_actions[index]);
        CHECK_EQ_STR(test, action->tool, inbox_tools[index]);
    }
}

static void front_inbox_rows_bind_pinned(ctest_t *test) {
    const ev_instance *serve = &front_system.subsystems[0].instances[INBOX_SERVE_INSTANCE];
    CHECK_EQ_U64(test, FRONT_SERVE_BINDS, INBOX_BIND_INDEX + 1u);
    CHECK_EQ_U64(test, serve->bind_count, FRONT_SERVE_BINDS + FRONT_BLOB_BINDS);
    if (serve->bind_count <= INBOX_BIND_INDEX) return;
    CHECK_EQ_U64(test, serve->binds[INBOX_BIND_INDEX].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + 7u);
    CHECK_EQ_U64(test, serve->binds[INBOX_BIND_INDEX].kind, MCP_CALL_REQUEST_8);
}

static void front_inbox_rows_totals_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, 22);
    CHECK_EQ_U64(test, FRONT_ACTIONS, 225);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_inbox_rows",
            {"family_pinned", front_inbox_rows_family_pinned},
            {"actions_pinned", front_inbox_rows_actions_pinned},
            {"bind_pinned", front_inbox_rows_bind_pinned},
            {"totals_pinned", front_inbox_rows_totals_pinned})
