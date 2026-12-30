#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/catalog/editorial_lock.h"

static const char *const entry_names[EDITORIAL_ENTRIES] = {
    "editorial.post_drafted", "editorial.post_stale", "editorial.post_approved",
    "editorial.post_scheduled", "editorial.post_rejected", "editorial.post_withdrawn",
    "editorial.pub_due", "editorial.pub_in_flight", "editorial.pub_live",
    "editorial.pub_failed", "editorial.pub_unknown", "editorial.pub_waits_person",
    "editorial.channel_set", "editorial.route_set", "editorial.channel_desc",
    "editorial.rejected", "editorial.draft_wanted", "editorial.edit_wanted",
    "editorial.approve_wanted", "editorial.reject_wanted", "editorial.withdraw_wanted",
    "editorial.stale_wanted", "editorial.schedule_wanted", "editorial.pub_due_wanted",
    "editorial.pub_flight_report", "editorial.pub_live_report", "editorial.pub_failed_report",
    "editorial.pub_unknown_report", "editorial.pub_wait_report", "editorial.rule_zone_set",
    "editorial.rule_cadence_set", "editorial.rule_quiet_date_set",
    "editorial.rule_quiet_date_removed", "editorial.rule_term_added",
    "editorial.rule_term_removed", "editorial.rule_slot_set", "editorial.rule_slot_removed",
    "editorial.post_missed", "editorial.missed_limit_set", "editorial.schedule_checked",
    "editorial.pub_due_checked", "clock.tick", "clock.wake",
    "editorial.planning_window_set", "editorial.pub_attention_needed",
    "editorial.route_ids_set", "editorial.image_base_set",
    "call.asked", "call.reply", "declare.row", "io.blob_part", "io.blob_close",
    "editorial.posting_approver_set", "editorial.posting_editor_set",
    "editorial.posting_audited", "editorial.posting_answered",
    "editorial.posting_edit_blob", "editorial.setup_audited",
    "editorial.setup_show_wanted", "io.blob_stored", "editorial.desk_cleared",
    "editorial.rule_week_batch_set", "editorial.week_batch_released",
    "editorial.pub_follow_op", "editorial.pub_follow_alert", "editorial.pub_follow_closed",
    "editorial.route_story_set",
    "editorial.route_form_set",
    "editorial.image_form_set",
    "editorial.post_images_set",
    "editorial.notices_set", "editorial.notice_wanted", "editorial.notices_told",
    "editorial.channel_account", "editorial.switch_agreed", "editorial.post_names_set"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= editorial_lock_len; position++) {
        bool starts_line = position == 0 || editorial_lock[position - 1] == '\n';
        if (starts_line && memcmp(editorial_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_identity_and_counts(ctest_t *test) {
    CHECK_EQ_STR(test, editorial_catalog.name, "posting.editorial");
    CHECK_EQ_U64(test, editorial_catalog.scope, 1);
    CHECK_EQ_U64(test, editorial_catalog.entry_count, 76);
    CHECK_EQ_U64(test, editorial_catalog.library_count, 4);
}

static void t_kinds_numbered_from_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_POST_DRAFTED, 4096);
    CHECK_EQ_U64(test, EDITORIAL_POST_STALE, 4097);
    CHECK_EQ_U64(test, EDITORIAL_POST_APPROVED, 4098);
    CHECK_EQ_U64(test, EDITORIAL_POST_SCHEDULED, 4099);
    CHECK_EQ_U64(test, EDITORIAL_POST_REJECTED, 4100);
    CHECK_EQ_U64(test, EDITORIAL_POST_WITHDRAWN, 4101);
    CHECK_EQ_U64(test, EDITORIAL_PUB_DUE, 4102);
    CHECK_EQ_U64(test, EDITORIAL_PUB_IN_FLIGHT, 4103);
    CHECK_EQ_U64(test, EDITORIAL_PUB_LIVE, 4104);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FAILED, 4105);
    CHECK_EQ_U64(test, EDITORIAL_PUB_UNKNOWN, 4106);
    CHECK_EQ_U64(test, EDITORIAL_PUB_WAITS_PERSON, 4107);
    CHECK_EQ_U64(test, EDITORIAL_CHANNEL_SET, 4108);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_SET, 4109);
    CHECK_EQ_U64(test, EDITORIAL_CHANNEL_DESC, 4110);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED, 4111);
}

static void t_appended_kinds_numbered_in_order(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_DRAFT_WANTED, 4112);
    CHECK_EQ_U64(test, EDITORIAL_EDIT_WANTED, 4113);
    CHECK_EQ_U64(test, EDITORIAL_APPROVE_WANTED, 4114);
    CHECK_EQ_U64(test, EDITORIAL_REJECT_WANTED, 4115);
    CHECK_EQ_U64(test, EDITORIAL_WITHDRAW_WANTED, 4116);
    CHECK_EQ_U64(test, EDITORIAL_STALE_WANTED, 4117);
    CHECK_EQ_U64(test, EDITORIAL_SCHEDULE_WANTED, 4118);
    CHECK_EQ_U64(test, EDITORIAL_PUB_DUE_WANTED, 4119);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FLIGHT_REPORT, 4120);
    CHECK_EQ_U64(test, EDITORIAL_PUB_LIVE_REPORT, 4121);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FAILED_REPORT, 4122);
    CHECK_EQ_U64(test, EDITORIAL_PUB_UNKNOWN_REPORT, 4123);
    CHECK_EQ_U64(test, EDITORIAL_PUB_WAIT_REPORT, 4124);
    CHECK_EQ_U64(test, EDITORIAL_RULE_ZONE_SET, 4125);
    CHECK_EQ_U64(test, EDITORIAL_RULE_CADENCE_SET, 4126);
    CHECK_EQ_U64(test, EDITORIAL_RULE_QUIET_DATE_SET, 4127);
    CHECK_EQ_U64(test, EDITORIAL_RULE_QUIET_DATE_REMOVED, 4128);
    CHECK_EQ_U64(test, EDITORIAL_RULE_TERM_ADDED, 4129);
    CHECK_EQ_U64(test, EDITORIAL_RULE_TERM_REMOVED, 4130);
    CHECK_EQ_U64(test, EDITORIAL_RULE_SLOT_SET, 4131);
    CHECK_EQ_U64(test, EDITORIAL_RULE_SLOT_REMOVED, 4132);
    CHECK_EQ_U64(test, EDITORIAL_POST_MISSED, 4133);
    CHECK_EQ_U64(test, EDITORIAL_MISSED_LIMIT_SET, 4134);
    CHECK_EQ_U64(test, EDITORIAL_SCHEDULE_CHECKED, 4135);
    CHECK_EQ_U64(test, EDITORIAL_PUB_DUE_CHECKED, 4136);
    CHECK_EQ_U64(test, EDITORIAL_CLOCK_TICK, 4137);
    CHECK_EQ_U64(test, EDITORIAL_CLOCK_WAKE, 4138);
}

static void t_drafting_kinds_numbered_in_order(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_PLANNING_WINDOW_SET, 4139);
    CHECK_EQ_U64(test, EDITORIAL_PUB_ATTENTION_NEEDED, 4140);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_IDS_SET, 4141);
    CHECK_EQ_U64(test, EDITORIAL_IMAGE_BASE_SET, 4142);
    CHECK_EQ_U64(test, EDITORIAL_CALL_ASKED, 4143);
    CHECK_EQ_U64(test, EDITORIAL_CALL_REPLY, 4144);
    CHECK_EQ_U64(test, EDITORIAL_DECLARE_ROW, 4145);
    CHECK_EQ_U64(test, EDITORIAL_IO_BLOB_PART, 4146);
    CHECK_EQ_U64(test, EDITORIAL_IO_BLOB_CLOSE, 4147);
    CHECK_EQ_U64(test, EDITORIAL_POSTING_APPROVER_SET, 4148);
    CHECK_EQ_U64(test, EDITORIAL_POSTING_EDITOR_SET, 4149);
    CHECK_EQ_U64(test, EDITORIAL_POSTING_AUDITED, 4150);
    CHECK_EQ_U64(test, EDITORIAL_POSTING_ANSWERED, 4151);
    CHECK_EQ_U64(test, EDITORIAL_POSTING_EDIT_BLOB, 4152);
    CHECK_EQ_U64(test, EDITORIAL_SETUP_AUDITED, 4153);
    CHECK_EQ_U64(test, EDITORIAL_SETUP_SHOW_WANTED, 4154);
    CHECK_EQ_U64(test, EDITORIAL_IO_BLOB_STORED, 4155);
    CHECK_EQ_U64(test, EDITORIAL_DESK_CLEARED, 4156);
    CHECK_EQ_U64(test, EDITORIAL_RULE_WEEK_BATCH_SET, 4157);
    CHECK_EQ_U64(test, EDITORIAL_WEEK_BATCH_RELEASED, 4158);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_OP, 4159);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_ALERT, 4160);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_CLOSED, 4161);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_STORY_SET, 4162);
}

static void t_form_kinds_numbered_in_order(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_FORM_SET, 4163);
    CHECK_EQ_U64(test, EDITORIAL_IMAGE_FORM_SET, 4164);
    CHECK_EQ_U64(test, EDITORIAL_POST_IMAGES_SET, 4165);
    CHECK_EQ_U64(test, EDITORIAL_NOTICES_SET, 4166);
    CHECK_EQ_U64(test, EDITORIAL_NOTICE_WANTED, 4167);
    CHECK_EQ_U64(test, EDITORIAL_NOTICES_TOLD, 4168);
    CHECK_EQ_U64(test, EDITORIAL_CHANNEL_ACCOUNT, 4169);
    CHECK_EQ_U64(test, EDITORIAL_SWITCH_AGREED, 4170);
    CHECK_EQ_U64(test, EDITORIAL_POST_NAMES_SET, 4171);
}

static void t_entries_resolve_in_order_and_reject_unknown_kinds(ctest_t *test) {
    for (uint16_t index = 0; index < EDITORIAL_ENTRIES; index++) {
        CHECK_EQ_STR(test, evcat_entry(&editorial_catalog, (uint16_t)(4096 + index))->name,
                     entry_names[index]);
    }
    CHECK(test, evcat_entry(&editorial_catalog, 4172) == NULL);
    CHECK(test, evcat_entry(&editorial_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&editorial_catalog, 8192) == NULL);
}

static void t_entries_carry_expected_borders_and_use(ctest_t *test) {
    for (uint16_t index = 0; index < EDITORIAL_ENTRIES; index++) {
        const ev_entry *entry = editorial_catalog.entries[index];
        bool internal = index == 39 || index == 40 || index == 55 || index == 56 || index == 58 ||
                        index == 62 || index == 72;
        ev_border wanted = internal ? EV_INTERNAL : EV_EXTERNAL;
        CHECK_EQ_I64(test, entry->border, wanted);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    }
}

static void t_lock_names_catalog_entries_and_head(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 posting.editorial 1\n"), 1);
    for (unsigned index = 0; index < EDITORIAL_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines(
        "head 76 c34724484b0a16fda8c49a3c69528866d8b3da867c161806170c5de30078b5b0\n"), 1);
}

static void t_lock_head_chain_bounds(ctest_t *test) {
    static const uint16_t bounds[] = {76, 75, 74, 73, 70, 67, 66, 65, 63, 62, 61, 57, 47, 45, 43, 16};
    uint8_t head[EVCAT_HASH_BYTES];
    for (size_t index = 0; index < sizeof bounds / sizeof bounds[0]; index++) {
        CHECK(test, evcat_head(&editorial_catalog, bounds[index], head));
    }
    CHECK(test, !evcat_head(&editorial_catalog, 77, head));
}

CTEST_SUITE("editorial_catalog",
            {"catalog_identity_and_counts", t_catalog_identity_and_counts},
            {"kinds_numbered_from_scope_base", t_kinds_numbered_from_scope_base},
            {"appended_kinds_numbered_in_order", t_appended_kinds_numbered_in_order},
            {"drafting_kinds_numbered_in_order", t_drafting_kinds_numbered_in_order},
            {"form_kinds_numbered_in_order", t_form_kinds_numbered_in_order},
            {"entries_resolve_in_order_and_reject_unknown_kinds",
             t_entries_resolve_in_order_and_reject_unknown_kinds},
            {"entries_carry_expected_borders_and_use", t_entries_carry_expected_borders_and_use},
            {"lock_names_catalog_entries_and_head", t_lock_names_catalog_entries_and_head},
            {"lock_head_chain_bounds", t_lock_head_chain_bounds})
