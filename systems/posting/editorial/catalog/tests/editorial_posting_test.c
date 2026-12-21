#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/declare/declare.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

static void t_posting_tool_layouts_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_posting_approver_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_posting_approver_set, enabled), 4);
    CHECK_EQ_U64(test, sizeof(editorial_posting_editor_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_posting_editor_set, role), 4);
    CHECK_EQ_U64(test, sizeof(editorial_posting_audited), 32);
    CHECK_EQ_U64(test, offsetof(editorial_posting_audited, call_conn), 16);
    CHECK_EQ_U64(test, offsetof(editorial_posting_audited, person), 24);
    CHECK_EQ_U64(test, offsetof(editorial_posting_audited, action), 28);
    CHECK_EQ_U64(test, offsetof(editorial_posting_audited, caller), 29);
    CHECK_EQ_U64(test, offsetof(editorial_posting_audited, outcome), 30);
    CHECK_EQ_U64(test, offsetof(editorial_posting_audited, reason), 31);
    CHECK_EQ_U64(test, sizeof(editorial_posting_answered), 96);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, post_id), 32);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, event_id), 48);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, period_from_utc), 64);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, period_to_utc), 72);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, revision), 80);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, count), 84);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, refused_count), 86);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, tail_bytes), 88);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, action), 90);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, outcome), 91);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, reason), 92);
    CHECK_EQ_U64(test, offsetof(editorial_posting_answered, has_blob), 93);
    CHECK_EQ_U64(test, sizeof(editorial_posting_edit_blob), 216);
    CHECK_EQ_U64(test, offsetof(editorial_posting_edit_blob, blob_hash), 48);
    CHECK_EQ_U64(test, offsetof(editorial_posting_edit_blob, images), 88);
}

static void t_desk_cleared_layout_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_desk_cleared), 8);
    CHECK_EQ_U64(test, offsetof(editorial_desk_cleared, site_id), 4);
    CHECK_EQ_U64(test, offsetof(editorial_desk_cleared, reason), 6);
    CHECK_EQ_U64(test, offsetof(editorial_desk_cleared, reserved), 7);
}

static evcat_validity editorial_posting_check_val(const ev_entry *entry, const void *item, uint32_t len) {
    unsigned char raw[256];
    memcpy(raw, item, len);
    return evcat_values(entry, raw, len);
}

static void t_posting_tool_bounds_checked(ctest_t *test) {
    editorial_posting_approver_set approver = {.person = 1, .enabled = 1};
    editorial_posting_editor_set editor = {.person = 1, .role = 2};
    editorial_posting_audited audit = {.person = 1, .action = 9, .caller = 3, .outcome = 4, .reason = 63};
    editorial_posting_answered answer = {.call = {.ticket = {.caller = 1}, .address = {.system = 7, .slot = 1}},
                                         .action = 0, .outcome = 1, .reason = 0, .has_blob = 1};
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_approver_set_entry, &approver, sizeof approver),
                 EVCAT_VALID);
    approver.person = 0;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_approver_set_entry, &approver, sizeof approver),
                 EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_editor_set_entry, &editor, sizeof editor),
                 EVCAT_VALID);
    editor.role = 3;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_editor_set_entry, &editor, sizeof editor),
                 EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_audited_entry, &audit, sizeof audit),
                 EVCAT_VALID);
    audit.outcome = 5;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_audited_entry, &audit, sizeof audit),
                 EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_answered_entry, &answer, sizeof answer),
                 EVCAT_VALID);
    answer.reason = 64;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_posting_answered_entry, &answer, sizeof answer),
                 EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, editorial_posting_answered_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, editorial_posting_edit_blob_entry.border, EV_INTERNAL);
}

static void t_desk_cleared_bounds_checked(ctest_t *test) {
    editorial_desk_cleared cleared = {.person = 5, .site_id = 65535, .reason = 11};
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_desk_cleared_entry, &cleared, sizeof cleared), EVCAT_VALID);
    cleared.reason = 0;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_desk_cleared_entry, &cleared, sizeof cleared),
                 EVCAT_OUT_OF_RANGE);
    cleared.reason = 12;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_desk_cleared_entry, &cleared, sizeof cleared),
                 EVCAT_OUT_OF_RANGE);
    cleared.reason = 1;
    cleared.site_id = 0;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_desk_cleared_entry, &cleared, sizeof cleared),
                 EVCAT_OUT_OF_RANGE);
    cleared.site_id = 1;
    cleared.person = 0;
    CHECK_EQ_I64(test, editorial_posting_check_val(&editorial_desk_cleared_entry, &cleared, sizeof cleared),
                 EVCAT_OUT_OF_RANGE);
}

static void t_posting_tool_table_valid_and_ordered(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&posting_tool_table), DECLARE_FINE);
    CHECK_EQ_U64(test, posting_tool_table.tool_count, 9);
    CHECK_EQ_U64(test, posting_tool_table.family_count, 1);
    CHECK_EQ_U64(test, posting_tool_table.action_count, 9);
    CHECK_EQ_STR(test, posting_family_rows[0].name, "posting");
    CHECK_EQ_STR(test, posting_action_rows[0].name, "waiting");
    CHECK_EQ_STR(test, posting_action_rows[1].name, "show");
    CHECK_EQ_STR(test, posting_action_rows[2].name, "edit");
    CHECK_EQ_STR(test, posting_action_rows[3].name, "approve");
    CHECK_EQ_STR(test, posting_action_rows[4].name, "approve_period");
    CHECK_EQ_STR(test, posting_action_rows[5].name, "reject");
    CHECK_EQ_STR(test, posting_action_rows[6].name, "withdraw");
    CHECK_EQ_STR(test, posting_action_rows[7].name, "schedule");
    CHECK_EQ_STR(test, posting_action_rows[8].name, "where");
    CHECK_EQ_STR(test, posting_tool_rows[0].name, "posting_waiting");
    CHECK_EQ_STR(test, posting_tool_rows[8].name, "posting_where");
    CHECK_EQ_U64(test, posting_tool_rows[0].annotations, 1);
    CHECK_EQ_U64(test, posting_tool_rows[1].annotations, 1);
    CHECK_EQ_U64(test, posting_tool_rows[6].annotations, 2);
    CHECK_EQ_U64(test, posting_tool_rows[8].annotations, 1);
}

CTEST_SUITE("editorial_posting",
            {"posting_tool_layouts_pinned", t_posting_tool_layouts_pinned},
            {"posting_tool_bounds_checked", t_posting_tool_bounds_checked},
            {"desk_cleared_layout_pinned", t_desk_cleared_layout_pinned},
            {"desk_cleared_bounds_checked", t_desk_cleared_bounds_checked},
            {"posting_tool_table_valid_and_ordered", t_posting_tool_table_valid_and_ordered})
