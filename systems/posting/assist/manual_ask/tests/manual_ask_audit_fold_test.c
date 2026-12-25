#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

static manual_ask_state manual_ask_audit_fold_state;
static manual_ask_state manual_ask_audit_fold_saved;
static unsigned char manual_ask_audit_fold_buf[256];

typedef struct manual_ask_audit_fold_audit_spec {
    uint8_t action;
    uint8_t caller;
    uint8_t outcome;
    uint8_t reason;
} manual_ask_audit_fold_audit_spec;

static void manual_ask_audit_fold_reset(void) {
    manual_ask_init(&manual_ask_audit_fold_state);
}

static void manual_ask_audit_fold_save(void) {
    memcpy(&manual_ask_audit_fold_saved, &manual_ask_audit_fold_state, sizeof manual_ask_audit_fold_state);
}

static bool manual_ask_audit_fold_same(void) {
    return memcmp(&manual_ask_audit_fold_saved, &manual_ask_audit_fold_state,
                  sizeof manual_ask_audit_fold_state) == 0;
}

static bool manual_ask_audit_fold_unapplied_bumped(void) {
    uint32_t before = manual_ask_audit_fold_saved.unapplied;
    uint32_t after = manual_ask_audit_fold_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    manual_ask_audit_fold_state.unapplied = before;
    same = manual_ask_audit_fold_same();
    manual_ask_audit_fold_state.unapplied = after;
    return same;
}

static void manual_ask_audit_fold_expect_drop(ctest_t *test, const ev_head *head, const void *payload) {
    manual_ask_audit_fold_save();
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, head, payload));
    CHECK(test, manual_ask_audit_fold_unapplied_bumped());
}

static void manual_ask_audit_fold_expect_shape_refused(ctest_t *test, const ev_head *head,
                                                       const void *payload) {
    manual_ask_audit_fold_save();
    CHECK(test, !manual_ask_fold(&manual_ask_audit_fold_state, head, payload));
    CHECK(test, manual_ask_audit_fold_unapplied_bumped());
}

static void manual_ask_audit_fold_editor_case(ctest_t *test, uint32_t person, uint8_t role,
                                              uint8_t reserved_first) {
    editorial_posting_editor_set item = {.person = person, .role = role};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof item, .time_us = 100};
    item.reserved[0] = reserved_first;
    manual_ask_audit_fold_reset();
    manual_ask_audit_fold_expect_drop(test, &head, &item);
}

static void manual_ask_audit_fold_approver_case(ctest_t *test, uint32_t person, uint8_t enabled,
                                                uint8_t reserved_first) {
    editorial_posting_approver_set item = {.person = person, .enabled = enabled};
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof item, .time_us = 100};
    item.reserved[0] = reserved_first;
    manual_ask_audit_fold_reset();
    manual_ask_audit_fold_expect_drop(test, &head, &item);
}

static void manual_ask_audit_fold_audit_case(ctest_t *test, const manual_ask_audit_fold_audit_spec *spec) {
    assist_manual_audited item = {.call_conn = 9u, .person = 5u, .action = spec->action,
                                  .caller = spec->caller, .outcome = spec->outcome, .reason = spec->reason};
    ev_head head = {.kind = ASSIST_MANUAL_AUDITED, .len = sizeof item, .time_us = 100};
    memset(&item.pub_id, 0x01, sizeof item.pub_id);
    manual_ask_audit_fold_reset();
    manual_ask_audit_fold_expect_drop(test, &head, &item);
}

static void t_manual_ask_audit_fold_null_arguments_refused(ctest_t *test) {
    editorial_posting_editor_set item = {.person = 1u, .role = 2u};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof item, .time_us = 100};
    manual_ask_audit_fold_reset();
    CHECK(test, !manual_ask_fold(NULL, &head, &item));
    manual_ask_audit_fold_save();
    CHECK(test, !manual_ask_fold(&manual_ask_audit_fold_state, NULL, &item));
    CHECK(test, manual_ask_audit_fold_same());
    CHECK(test, !manual_ask_fold(&manual_ask_audit_fold_state, &head, NULL));
    CHECK(test, manual_ask_audit_fold_same());
}

static void t_manual_ask_audit_fold_unknown_kind_refused(ctest_t *test) {
    ev_head head = {.kind = 65535u, .len = 8u, .time_us = 100};
    manual_ask_audit_fold_reset();
    memset(manual_ask_audit_fold_buf, 0x61, 8u);
    manual_ask_audit_fold_expect_shape_refused(test, &head, manual_ask_audit_fold_buf);
}

static void t_manual_ask_audit_fold_editor_bad_len_refused(ctest_t *test) {
    editorial_posting_editor_set item = {.person = 1u, .role = 2u};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof item - 1u, .time_us = 100};
    manual_ask_audit_fold_reset();
    memset(manual_ask_audit_fold_buf, 0, sizeof manual_ask_audit_fold_buf);
    memcpy(manual_ask_audit_fold_buf, &item, sizeof item);
    manual_ask_audit_fold_expect_shape_refused(test, &head, manual_ask_audit_fold_buf);
    head.len = sizeof item + 1u;
    manual_ask_audit_fold_expect_shape_refused(test, &head, manual_ask_audit_fold_buf);
}

static void t_manual_ask_audit_fold_editor_person_zero_dropped(ctest_t *test) {
    manual_ask_audit_fold_editor_case(test, 0u, 2u, 0u);
}

static void t_manual_ask_audit_fold_editor_role_3_dropped(ctest_t *test) {
    manual_ask_audit_fold_editor_case(test, 1u, 3u, 0u);
}

static void t_manual_ask_audit_fold_editor_reserved_nonzero_dropped(ctest_t *test) {
    manual_ask_audit_fold_editor_case(test, 1u, 2u, 1u);
}

static void t_manual_ask_audit_fold_editor_add_update_remove(ctest_t *test) {
    editorial_posting_editor_set item = {.person = 7u, .role = 2u};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof item, .time_us = 100};
    manual_ask_audit_fold_reset();
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_audit_fold_state.editor_count, 1u);
    CHECK_EQ_U64(test, manual_ask_role_of(&manual_ask_audit_fold_state, 7u), 2u);
    item.role = 1u;
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_audit_fold_state.editor_count, 1u);
    CHECK_EQ_U64(test, manual_ask_role_of(&manual_ask_audit_fold_state, 7u), 1u);
    item.role = 0u;
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_audit_fold_state.editor_count, 0u);
    CHECK_EQ_U64(test, manual_ask_role_of(&manual_ask_audit_fold_state, 7u), 0u);
    item.person = 8u;
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_unapplied_count(&manual_ask_audit_fold_state), 0u);
}

static void t_manual_ask_audit_fold_approver_person_zero_dropped(ctest_t *test) {
    manual_ask_audit_fold_approver_case(test, 0u, 1u, 0u);
}

static void t_manual_ask_audit_fold_approver_enabled_2_dropped(ctest_t *test) {
    manual_ask_audit_fold_approver_case(test, 1u, 2u, 0u);
}

static void t_manual_ask_audit_fold_approver_reserved_nonzero_dropped(ctest_t *test) {
    manual_ask_audit_fold_approver_case(test, 1u, 1u, 1u);
}

static void t_manual_ask_audit_fold_approver_add_disable(ctest_t *test) {
    editorial_posting_approver_set item = {.person = 9u, .enabled = 1u};
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof item, .time_us = 100};
    manual_ask_audit_fold_reset();
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_audit_fold_state.approver_count, 1u);
    CHECK(test, manual_ask_is_approver(&manual_ask_audit_fold_state, 9u));
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_audit_fold_state.approver_count, 1u);
    item.enabled = 0u;
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_audit_fold_state.approver_count, 0u);
    CHECK(test, !manual_ask_is_approver(&manual_ask_audit_fold_state, 9u));
    item.person = 10u;
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_unapplied_count(&manual_ask_audit_fold_state), 0u);
}

static void t_manual_ask_audit_fold_audit_bad_len_refused(ctest_t *test) {
    assist_manual_audited item = {.action = 0u, .caller = 0u, .outcome = 1u, .reason = 0u};
    ev_head head = {.kind = ASSIST_MANUAL_AUDITED, .len = sizeof item - 1u, .time_us = 100};
    manual_ask_audit_fold_reset();
    memset(manual_ask_audit_fold_buf, 0, sizeof manual_ask_audit_fold_buf);
    memcpy(manual_ask_audit_fold_buf, &item, sizeof item);
    manual_ask_audit_fold_expect_shape_refused(test, &head, manual_ask_audit_fold_buf);
}

static void t_manual_ask_audit_fold_audit_action_5_dropped(ctest_t *test) {
    static const manual_ask_audit_fold_audit_spec spec = {.action = 5u, .caller = 1u, .outcome = 1u, .reason = 0u};
    manual_ask_audit_fold_audit_case(test, &spec);
}

static void t_manual_ask_audit_fold_audit_caller_6_dropped(ctest_t *test) {
    static const manual_ask_audit_fold_audit_spec spec = {.action = 0u, .caller = 6u, .outcome = 1u, .reason = 0u};
    manual_ask_audit_fold_audit_case(test, &spec);
}

static void t_manual_ask_audit_fold_audit_workers_kept(ctest_t *test) {
    assist_manual_audited item = {.call_conn = 9u, .person = 5u, .caller = 4u, .outcome = 1u};
    ev_head head = {.kind = ASSIST_MANUAL_AUDITED, .len = sizeof item, .time_us = 100};
    manual_ask_audit_fold_reset();
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK(test, manual_ask_audit_last(&manual_ask_audit_fold_state) != NULL);
    item.caller = 5u;
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_audit_fold_state.unapplied, 0u);
}

static void t_manual_ask_audit_fold_audit_outcome_0_dropped(ctest_t *test) {
    static const manual_ask_audit_fold_audit_spec spec = {.action = 0u, .caller = 1u, .outcome = 0u, .reason = 0u};
    manual_ask_audit_fold_audit_case(test, &spec);
}

static void t_manual_ask_audit_fold_audit_outcome_5_dropped(ctest_t *test) {
    static const manual_ask_audit_fold_audit_spec spec = {.action = 0u, .caller = 1u, .outcome = 5u, .reason = 0u};
    manual_ask_audit_fold_audit_case(test, &spec);
}

static void t_manual_ask_audit_fold_audit_reason_16_dropped(ctest_t *test) {
    static const manual_ask_audit_fold_audit_spec spec = {.action = 0u, .caller = 1u, .outcome = 1u, .reason = 16u};
    manual_ask_audit_fold_audit_case(test, &spec);
}

static void t_manual_ask_audit_fold_audit_stored(ctest_t *test) {
    assist_manual_audited item = {.call_conn = 9u, .person = 5u, .action = 4u, .caller = 3u,
                                  .outcome = 4u, .reason = 15u};
    ev_head head = {.kind = ASSIST_MANUAL_AUDITED, .len = sizeof item, .time_us = 100};
    const assist_manual_audited *last;
    manual_ask_audit_fold_reset();
    CHECK(test, manual_ask_fold(&manual_ask_audit_fold_state, &head, &item));
    CHECK_EQ_U64(test, manual_ask_unapplied_count(&manual_ask_audit_fold_state), 0u);
    CHECK_EQ_U64(test, manual_ask_audit_total(&manual_ask_audit_fold_state), 1u);
    last = manual_ask_audit_last(&manual_ask_audit_fold_state);
    CHECK(test, last != NULL);
    CHECK_EQ_U64(test, last->action, 4u);
    CHECK_EQ_U64(test, last->reason, 15u);
}

static void t_manual_ask_audit_fold_accessors_null_safe(ctest_t *test) {
    manual_ask_init(NULL);
    CHECK_EQ_U64(test, manual_ask_role_of(NULL, 1u), 0u);
    CHECK(test, !manual_ask_is_approver(NULL, 1u));
    CHECK_EQ_U64(test, manual_ask_audit_total(NULL), 0u);
    CHECK(test, manual_ask_audit_last(NULL) == NULL);
    CHECK_EQ_U64(test, manual_ask_unapplied_count(NULL), 0u);
    manual_ask_audit_fold_reset();
    CHECK(test, manual_ask_audit_last(&manual_ask_audit_fold_state) == NULL);
    CHECK_EQ_U64(test, manual_ask_role_of(&manual_ask_audit_fold_state, 0u), 0u);
    CHECK(test, !manual_ask_is_approver(&manual_ask_audit_fold_state, 0u));
}

CTEST_SUITE("manual_ask_audit_fold",
            {"fold_null_arguments_refused", t_manual_ask_audit_fold_null_arguments_refused},
            {"fold_unknown_kind_refused", t_manual_ask_audit_fold_unknown_kind_refused},
            {"fold_editor_bad_len_refused", t_manual_ask_audit_fold_editor_bad_len_refused},
            {"fold_editor_person_zero_dropped", t_manual_ask_audit_fold_editor_person_zero_dropped},
            {"fold_editor_role_3_dropped", t_manual_ask_audit_fold_editor_role_3_dropped},
            {"fold_editor_reserved_nonzero_dropped", t_manual_ask_audit_fold_editor_reserved_nonzero_dropped},
            {"fold_editor_add_update_remove", t_manual_ask_audit_fold_editor_add_update_remove},
            {"fold_approver_person_zero_dropped", t_manual_ask_audit_fold_approver_person_zero_dropped},
            {"fold_approver_enabled_2_dropped", t_manual_ask_audit_fold_approver_enabled_2_dropped},
            {"fold_approver_reserved_nonzero_dropped", t_manual_ask_audit_fold_approver_reserved_nonzero_dropped},
            {"fold_approver_add_disable", t_manual_ask_audit_fold_approver_add_disable},
            {"fold_audit_bad_len_refused", t_manual_ask_audit_fold_audit_bad_len_refused},
            {"fold_audit_action_5_dropped", t_manual_ask_audit_fold_audit_action_5_dropped},
            {"fold_audit_caller_6_dropped", t_manual_ask_audit_fold_audit_caller_6_dropped},
            {"fold_audit_workers_kept", t_manual_ask_audit_fold_audit_workers_kept},
            {"fold_audit_outcome_0_dropped", t_manual_ask_audit_fold_audit_outcome_0_dropped},
            {"fold_audit_outcome_5_dropped", t_manual_ask_audit_fold_audit_outcome_5_dropped},
            {"fold_audit_reason_16_dropped", t_manual_ask_audit_fold_audit_reason_16_dropped},
            {"fold_audit_stored", t_manual_ask_audit_fold_audit_stored},
            {"fold_accessors_null_safe", t_manual_ask_audit_fold_accessors_null_safe})
