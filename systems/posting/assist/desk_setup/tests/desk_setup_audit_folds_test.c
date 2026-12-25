#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

static desk_setup_state desk_setup_audit_folds_state;
static desk_setup_state desk_setup_audit_folds_saved;
static unsigned char desk_setup_audit_folds_payload[160];
static desk_setup_bench desk_setup_audit_folds_bench;

static const assist_setup_audited desk_setup_audit_folds_good_audit = {
    .action = 4u, .caller = 1u, .setting_kind = 2u, .outcome = 1u, .reason = 0u
};

static void desk_setup_audit_folds_reset(void) {
    memset(&desk_setup_audit_folds_state, 0, sizeof desk_setup_audit_folds_state);
}

static void desk_setup_audit_folds_save(void) {
    memcpy(&desk_setup_audit_folds_saved, &desk_setup_audit_folds_state,
           sizeof desk_setup_audit_folds_state);
}

static bool desk_setup_audit_folds_same(void) {
    return memcmp(&desk_setup_audit_folds_saved, &desk_setup_audit_folds_state,
                  sizeof desk_setup_audit_folds_state) == 0;
}

static bool desk_setup_audit_folds_unapplied_bumped(void) {
    uint32_t before = desk_setup_audit_folds_saved.unapplied;
    uint32_t after = desk_setup_audit_folds_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    desk_setup_audit_folds_state.unapplied = before;
    same = desk_setup_audit_folds_same();
    desk_setup_audit_folds_state.unapplied = after;
    return same;
}

static bool desk_setup_audit_folds_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void desk_setup_audit_folds_audited(ctest_t *test, const assist_setup_audited *event) {
    ev_head head = {.kind = ASSIST_SETUP_AUDITED, .len = 56u, .time_us = 100};
    bool result;
    desk_setup_audit_folds_reset();
    desk_setup_audit_folds_save();
    result = desk_setup_fold(&desk_setup_audit_folds_state, &head, event);
    CHECK(test, result);
    CHECK(test, desk_setup_audit_folds_unapplied_bumped());
}

static void desk_setup_audit_folds_bad_shape(ctest_t *test, uint16_t kind, uint32_t length) {
    ev_head head = {.kind = kind, .len = length, .time_us = 100};
    bool result;
    desk_setup_audit_folds_reset();
    desk_setup_audit_folds_save();
    memset(desk_setup_audit_folds_payload, 0x61, sizeof desk_setup_audit_folds_payload);
    result = desk_setup_fold(&desk_setup_audit_folds_state, &head, desk_setup_audit_folds_payload);
    CHECK(test, !result);
    CHECK(test, desk_setup_audit_folds_unapplied_bumped());
}

static bool desk_setup_audit_folds_apply_added(uint32_t person, const char *email, uint64_t source_seq) {
    people_added item = {.person = person, .name_bytes = 1u, .email_bytes = 0u};
    size_t email_len = strlen(email);
    ev_head head;
    if (!desk_setup_audit_folds_u16(email_len, &item.email_bytes)) return false;
    head = (ev_head){.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = 9u + item.email_bytes,
                     .cause = source_seq};
    memcpy(desk_setup_audit_folds_payload, &item, sizeof item);
    desk_setup_audit_folds_payload[8] = 0x6Eu;
    memcpy(desk_setup_audit_folds_payload + 9u, email, email_len);
    return desk_setup_fold(&desk_setup_audit_folds_state, &head, desk_setup_audit_folds_payload);
}

static bool desk_setup_audit_folds_apply_email(uint32_t person, const char *email, uint64_t source_seq) {
    people_email_set item = {.person = person, .email_bytes = 0u};
    size_t email_len = strlen(email);
    ev_head head;
    if (!desk_setup_audit_folds_u16(email_len, &item.email_bytes)) return false;
    head = (ev_head){.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .len = 8u + item.email_bytes,
                     .cause = source_seq};
    memcpy(desk_setup_audit_folds_payload, &item, sizeof item);
    memcpy(desk_setup_audit_folds_payload + 8u, email, email_len);
    return desk_setup_fold(&desk_setup_audit_folds_state, &head, desk_setup_audit_folds_payload);
}

static bool desk_setup_audit_folds_apply_seeded(const char *email, uint64_t source_seq) {
    people_owners_seeded item = {.count = 1u, .email_1_bytes = 0u};
    size_t email_len = strlen(email);
    ev_head head;
    if (email_len > UINT8_MAX) return false;
    memcpy(&item.email_1_bytes, &email_len, sizeof item.email_1_bytes);
    head = (ev_head){.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .len = 8u + item.email_1_bytes,
                     .cause = source_seq};
    memcpy(desk_setup_audit_folds_payload, &item, sizeof item);
    memcpy(desk_setup_audit_folds_payload + 8u, email, email_len);
    return desk_setup_fold(&desk_setup_audit_folds_state, &head, desk_setup_audit_folds_payload);
}

static void t_desk_setup_audit_folds_audit_action_160(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    item.action = 160u;
    desk_setup_audit_folds_audited(test, &item);
}

static void t_desk_setup_audit_folds_audit_caller_6(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    item.caller = 6u;
    desk_setup_audit_folds_audited(test, &item);
}

static void t_desk_setup_audit_folds_audit_workers_kept(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    ev_head head = {.kind = ASSIST_SETUP_AUDITED, .len = 56u, .time_us = 100};
    desk_setup_audit_folds_reset();
    item.caller = 4u;
    CHECK(test, desk_setup_fold(&desk_setup_audit_folds_state, &head, &item));
    item.caller = 5u;
    CHECK(test, desk_setup_fold(&desk_setup_audit_folds_state, &head, &item));
    CHECK_EQ_U64(test, desk_setup_audit_folds_state.unapplied, 0u);
}

static void t_desk_setup_audit_folds_audit_setting_16(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    item.setting_kind = 16u;
    desk_setup_audit_folds_audited(test, &item);
}

static void t_desk_setup_audit_folds_audit_outcome_0(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    item.outcome = 0u;
    desk_setup_audit_folds_audited(test, &item);
}

static void t_desk_setup_audit_folds_audit_outcome_5(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    item.outcome = 5u;
    desk_setup_audit_folds_audited(test, &item);
}

static void t_desk_setup_audit_folds_audit_reason_64(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    item.reason = 64u;
    desk_setup_audit_folds_audited(test, &item);
}

static void t_desk_setup_audit_folds_audit_reserved_nonzero(ctest_t *test) {
    assist_setup_audited item = desk_setup_audit_folds_good_audit;
    item.reserved[0] = 1u;
    desk_setup_audit_folds_audited(test, &item);
}

static void t_desk_setup_audit_folds_bad_shape_added_7(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, POSTING_FOREIGN_PEOPLE_ADDED, 7u);
}

static void t_desk_setup_audit_folds_bad_shape_email_7(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, POSTING_FOREIGN_PEOPLE_EMAIL_SET, 7u);
}

static void t_desk_setup_audit_folds_bad_shape_seeded_7(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, 7u);
}

static void t_desk_setup_audit_folds_bad_shape_removed_7(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, POSTING_FOREIGN_PEOPLE_REMOVED, 7u);
}

static void t_desk_setup_audit_folds_bad_shape_removed_9(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, POSTING_FOREIGN_PEOPLE_REMOVED, 9u);
}

static void t_desk_setup_audit_folds_bad_shape_audited_55(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, ASSIST_SETUP_AUDITED, 55u);
}

static void t_desk_setup_audit_folds_bad_shape_audited_57(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, ASSIST_SETUP_AUDITED, 57u);
}

static void t_desk_setup_audit_folds_bad_shape_unknown_kind(ctest_t *test) {
    desk_setup_audit_folds_bad_shape(test, 65535u, 8u);
}

static void t_desk_setup_audit_folds_fold_null_state(ctest_t *test) {
    people_removed item = {.person = 1u};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = 8u, .time_us = 100};
    CHECK(test, !desk_setup_fold(NULL, &head, &item));
}

static void t_desk_setup_audit_folds_fold_null_head(ctest_t *test) {
    people_removed item = {.person = 1u};
    desk_setup_audit_folds_reset();
    desk_setup_audit_folds_save();
    CHECK(test, !desk_setup_fold(&desk_setup_audit_folds_state, NULL, &item));
    CHECK(test, desk_setup_audit_folds_same());
}

static void t_desk_setup_audit_folds_fold_null_payload(ctest_t *test) {
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = 8u, .time_us = 100};
    desk_setup_audit_folds_reset();
    desk_setup_audit_folds_save();
    CHECK(test, !desk_setup_fold(&desk_setup_audit_folds_state, &head, NULL));
    CHECK(test, desk_setup_audit_folds_same());
}

static void t_desk_setup_audit_folds_added_stale_dropped(ctest_t *test) {
    desk_setup_audit_folds_reset();
    CHECK(test, desk_setup_audit_folds_apply_added(1u, "abc", 200));
    desk_setup_audit_folds_save();
    CHECK(test, desk_setup_audit_folds_apply_added(1u, "xyz", 100));
    CHECK(test, desk_setup_audit_folds_same());
    CHECK_EQ_U64(test, desk_setup_audit_folds_state.people[0].email_bytes, 3);
    CHECK_EQ_MEM(test, desk_setup_audit_folds_state.people[0].email, 3, "abc", 3);
}

static void t_desk_setup_audit_folds_email_stale_dropped(ctest_t *test) {
    desk_setup_audit_folds_reset();
    CHECK(test, desk_setup_audit_folds_apply_added(1u, "abc", 200));
    desk_setup_audit_folds_save();
    CHECK(test, desk_setup_audit_folds_apply_email(1u, "xyz", 100));
    CHECK(test, desk_setup_audit_folds_same());
    CHECK_EQ_MEM(test, desk_setup_audit_folds_state.people[0].email, 3, "abc", 3);
}

static void t_desk_setup_audit_folds_removed_stale_dropped(ctest_t *test) {
    people_removed item = {.person = 1u};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = 8u, .cause = 100u};
    desk_setup_audit_folds_reset();
    CHECK(test, desk_setup_audit_folds_apply_added(1u, "abc", 200));
    desk_setup_audit_folds_save();
    CHECK(test, desk_setup_fold(&desk_setup_audit_folds_state, &head, &item));
    CHECK(test, desk_setup_audit_folds_same());
    CHECK_EQ_U64(test, desk_setup_audit_folds_state.people[0].active, 1);
}

static void t_desk_setup_audit_folds_seeded_stale_dropped(ctest_t *test) {
    desk_setup_audit_folds_reset();
    CHECK(test, desk_setup_audit_folds_apply_seeded("owner@venue-example.test", 200));
    desk_setup_audit_folds_save();
    CHECK(test, desk_setup_audit_folds_apply_seeded("other@venue-example.test", 100));
    CHECK(test, desk_setup_audit_folds_same());
    CHECK_EQ_U64(test, desk_setup_audit_folds_state.owner_count, 1);
}

static void t_desk_setup_audit_folds_stored_playbook_name_over_32_omitted(ctest_t *test) {
    desk_jobs_state *jobs;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_folds_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    jobs = desk_setup_bench_jobs();
    jobs->playbooks[0].present = 1u;
    jobs->playbooks[0].name_bytes = 33u;
    memset(jobs->playbooks[0].playbook_name, 0x61, sizeof jobs->playbooks[0].playbook_name);
    jobs->playbooks[0].playbook_hash[0] = 0xABu;
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_folds_bench, 3u,
                                                 "{\"channel\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_folds_bench.reply_error, 0);
    CHECK(test, strstr(desk_setup_audit_folds_bench.reply_text, "ch=1") != NULL);
    CHECK(test, strstr(desk_setup_audit_folds_bench.reply_text, "playbook=") == NULL);
    CHECK(test, desk_setup_audit_state_same());
}

CTEST_SUITE("desk_setup_audit_folds",
            {"audit_action_160", t_desk_setup_audit_folds_audit_action_160},
            {"audit_caller_6", t_desk_setup_audit_folds_audit_caller_6},
            {"audit_workers_kept", t_desk_setup_audit_folds_audit_workers_kept},
            {"audit_setting_16", t_desk_setup_audit_folds_audit_setting_16},
            {"audit_outcome_0", t_desk_setup_audit_folds_audit_outcome_0},
            {"audit_outcome_5", t_desk_setup_audit_folds_audit_outcome_5},
            {"audit_reason_64", t_desk_setup_audit_folds_audit_reason_64},
            {"audit_reserved_nonzero", t_desk_setup_audit_folds_audit_reserved_nonzero},
            {"bad_shape_added_7", t_desk_setup_audit_folds_bad_shape_added_7},
            {"bad_shape_email_7", t_desk_setup_audit_folds_bad_shape_email_7},
            {"bad_shape_seeded_7", t_desk_setup_audit_folds_bad_shape_seeded_7},
            {"bad_shape_removed_7", t_desk_setup_audit_folds_bad_shape_removed_7},
            {"bad_shape_removed_9", t_desk_setup_audit_folds_bad_shape_removed_9},
            {"bad_shape_audited_55", t_desk_setup_audit_folds_bad_shape_audited_55},
            {"bad_shape_audited_57", t_desk_setup_audit_folds_bad_shape_audited_57},
            {"bad_shape_unknown_kind", t_desk_setup_audit_folds_bad_shape_unknown_kind},
            {"fold_null_state", t_desk_setup_audit_folds_fold_null_state},
            {"fold_null_head", t_desk_setup_audit_folds_fold_null_head},
            {"fold_null_payload", t_desk_setup_audit_folds_fold_null_payload},
            {"added_stale_dropped", t_desk_setup_audit_folds_added_stale_dropped},
            {"email_stale_dropped", t_desk_setup_audit_folds_email_stale_dropped},
            {"removed_stale_dropped", t_desk_setup_audit_folds_removed_stale_dropped},
            {"seeded_stale_dropped", t_desk_setup_audit_folds_seeded_stale_dropped},
            {"stored_playbook_name_over_32_omitted", t_desk_setup_audit_folds_stored_playbook_name_over_32_omitted})
