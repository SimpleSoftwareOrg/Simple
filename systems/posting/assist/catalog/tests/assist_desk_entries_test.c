#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/declare/declare.h"
#include "systems/posting/assist/catalog/assist_catalog.h"

static unsigned char desk_payload[64];

static bool desk_fixed_valid(const ev_entry *entry, const void *value, size_t bytes) {
    memset(desk_payload, 0, sizeof desk_payload);
    memcpy(desk_payload, value, bytes);
    return evcat_values(entry, desk_payload, entry->fixed_bytes) == EVCAT_VALID;
}

static void t_desk_kinds_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, ASSIST_CALL_ASKED, 16396);
    CHECK_EQ_U64(test, ASSIST_CALL_REPLY, 16397);
    CHECK_EQ_U64(test, ASSIST_DECLARE_ROW, 16398);
    CHECK_EQ_U64(test, ASSIST_DESK_CALLER_SET, 16399);
    CHECK_EQ_U64(test, ASSIST_DESK_SITE_SET, 16400);
    CHECK_EQ_U64(test, ASSIST_DESK_LEASE_MINUTES_SET, 16401);
    CHECK_EQ_U64(test, ASSIST_LEASE_RENEWED, 16402);
    CHECK_EQ_U64(test, ASSIST_DESK_AUDITED, 16403);
    CHECK_EQ_U64(test, ASSIST_DESK_TOOLS, 3);
    CHECK_EQ_U64(test, ASSIST_DESK_ACTIONS, 3);
    CHECK_EQ_U64(test, ASSIST_DESK_FAMILIES, 0);
    CHECK_EQ_U64(test, ASSIST_DESK_CALLERS_MAX, 16);
    CHECK_EQ_U64(test, ASSIST_DESK_LEASE_MIN, 1);
    CHECK_EQ_U64(test, ASSIST_DESK_LEASE_MAX, 120);
    CHECK_EQ_U64(test, ASSIST_DESK_FLAGS_MAX, 3);
}

static void t_desk_entries_layouts_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(assist_desk_caller_set), 8);
    CHECK_EQ_U64(test, offsetof(assist_desk_caller_set, enabled), 4);
    CHECK_EQ_U64(test, sizeof(assist_desk_site_set), 8);
    CHECK_EQ_U64(test, offsetof(assist_desk_site_set, channel), 2);
    CHECK_EQ_U64(test, offsetof(assist_desk_site_set, flags), 3);
    CHECK_EQ_U64(test, sizeof(assist_desk_lease_minutes_set), 8);
    CHECK_EQ_U64(test, sizeof(assist_lease_renewed), 40);
    CHECK_EQ_U64(test, offsetof(assist_lease_renewed, lease_seq), 16);
    CHECK_EQ_U64(test, offsetof(assist_lease_renewed, lease_end_utc), 24);
    CHECK_EQ_U64(test, offsetof(assist_lease_renewed, worker_id), 32);
    CHECK_EQ_U64(test, sizeof(assist_desk_audited), 32);
    CHECK_EQ_U64(test, offsetof(assist_desk_audited, call_conn), 16);
    CHECK_EQ_U64(test, offsetof(assist_desk_audited, person), 24);
    CHECK_EQ_U64(test, offsetof(assist_desk_audited, action), 28);
    CHECK_EQ_U64(test, offsetof(assist_desk_audited, caller), 29);
    CHECK_EQ_U64(test, offsetof(assist_desk_audited, outcome), 30);
    CHECK_EQ_U64(test, offsetof(assist_desk_audited, reason), 31);
}

static void t_desk_config_entries_bounds_checked(ctest_t *test) {
    assist_desk_caller_set caller = {.person = 7, .enabled = 1};
    assist_desk_site_set site = {.site_id = 3, .channel = 7, .flags = 3};
    assist_desk_lease_minutes_set lease = {.lease_minutes = 15};
    CHECK(test, desk_fixed_valid(&assist_desk_caller_set_entry, &caller, sizeof caller));
    caller.person = 0;
    CHECK(test, !desk_fixed_valid(&assist_desk_caller_set_entry, &caller, sizeof caller));
    CHECK(test, desk_fixed_valid(&assist_desk_site_set_entry, &site, sizeof site));
    site.flags = 4;
    CHECK(test, !desk_fixed_valid(&assist_desk_site_set_entry, &site, sizeof site));
    CHECK(test, desk_fixed_valid(&assist_desk_lease_minutes_set_entry, &lease, sizeof lease));
    lease.lease_minutes = 121;
    CHECK(test, !desk_fixed_valid(&assist_desk_lease_minutes_set_entry, &lease, sizeof lease));
}

static void t_desk_lease_audit_bounds_checked(ctest_t *test) {
    assist_lease_renewed renewed = {.lease_seq = 1, .lease_end_utc = 1000, .worker_id = 7};
    assist_desk_audited audited = {.call_conn = 5, .person = 7, .action = 0, .caller = 2, .outcome = 1, .reason = 0};
    CHECK(test, desk_fixed_valid(&assist_lease_renewed_entry, &renewed, sizeof renewed));
    renewed.lease_seq = 0;
    CHECK(test, !desk_fixed_valid(&assist_lease_renewed_entry, &renewed, sizeof renewed));
    CHECK(test, desk_fixed_valid(&assist_desk_audited_entry, &audited, sizeof audited));
    audited.outcome = 5;
    CHECK(test, !desk_fixed_valid(&assist_desk_audited_entry, &audited, sizeof audited));
}

static void t_desk_tool_table_is_valid(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&assist_desk_tool_table), DECLARE_FINE);
    CHECK_EQ_STR(test, assist_desk_action_rows[0].family, "posting");
    CHECK_EQ_STR(test, assist_desk_action_rows[0].name, "desk_claim");
    CHECK_EQ_STR(test, assist_desk_action_rows[1].name, "desk_report");
    CHECK_EQ_STR(test, assist_desk_action_rows[2].name, "desk_renew");
    CHECK_EQ_STR(test, assist_desk_tool_rows[0].name, "posting_desk_claim");
    CHECK_EQ_STR(test, assist_desk_tool_rows[1].name, "posting_desk_report");
    CHECK_EQ_STR(test, assist_desk_tool_rows[2].name, "posting_desk_renew");
    CHECK_EQ_U64(test, assist_desk_tool_rows[0].annotations, 0);
    CHECK_EQ_U64(test, assist_desk_tool_rows[1].annotations, 0);
    CHECK_EQ_U64(test, assist_desk_tool_rows[2].annotations, 0);
}

CTEST_SUITE("assist_desk_entries",
            {"desk_kinds_and_limits_pinned", t_desk_kinds_and_limits_pinned},
            {"desk_entries_layouts_pinned", t_desk_entries_layouts_pinned},
            {"desk_config_entries_bounds_checked", t_desk_config_entries_bounds_checked},
            {"desk_lease_audit_bounds_checked", t_desk_lease_audit_bounds_checked},
            {"desk_tool_table_is_valid", t_desk_tool_table_is_valid})
