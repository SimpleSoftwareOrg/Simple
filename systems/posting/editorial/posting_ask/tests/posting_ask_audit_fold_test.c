#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"

static void t_posting_ask_audit_approver_fold_refused(ctest_t *test) {
    editorial_posting_approver_set bad_events[4] = {
        {.person = 0u, .enabled = 1u},
        {.person = 5u, .enabled = 2u},
        {.person = 5u, .enabled = 1u, .reserved = {1u, 0u, 0u}},
        {.person = 5u, .enabled = 0u, .reserved = {0u, 0u, 1u}}
    };
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof(editorial_posting_approver_set), .seq = 1u};
    posting_ask_access *access;
    posting_ask_audit_open(test);
    access = posting_ask_bench_access();
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        CHECK(test, posting_ask_fold(access, &head, &bad_events[idx]));
        CHECK_EQ_U64(test, posting_ask_approver_count(access), 0u);
        CHECK_EQ_U64(test, posting_ask_unapplied_count(access), idx + 1u);
    }
    CHECK(test, !posting_ask_is_approver(access, 5u));
}

static void t_posting_ask_audit_editor_fold_refused(ctest_t *test) {
    editorial_posting_editor_set bad_events[4] = {
        {.person = 0u, .role = 1u},
        {.person = 5u, .role = 3u},
        {.person = 5u, .role = 1u, .reserved = {1u, 0u, 0u}},
        {.person = 5u, .role = 2u, .reserved = {0u, 1u, 0u}}
    };
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof(editorial_posting_editor_set), .seq = 1u};
    posting_ask_access *access;
    posting_ask_audit_open(test);
    access = posting_ask_bench_access();
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        CHECK(test, posting_ask_fold(access, &head, &bad_events[idx]));
        CHECK_EQ_U64(test, posting_ask_editor_count(access), 0u);
        CHECK_EQ_U64(test, posting_ask_unapplied_count(access), idx + 1u);
    }
    CHECK_EQ_U64(test, posting_ask_role_of(access, 5u), POSTING_ROLE_NONE);
}

static void t_posting_ask_audit_audited_fold_refused(ctest_t *test) {
    editorial_posting_audited bad_events[6] = {
        {.action = 24u, .caller = 1u, .outcome = 1u, .reason = 0u},
        {.action = 0u, .caller = 6u, .outcome = 1u, .reason = 0u},
        {.action = 0u, .caller = 1u, .outcome = 0u, .reason = 0u},
        {.action = 0u, .caller = 1u, .outcome = 5u, .reason = 0u},
        {.action = 0u, .caller = 1u, .outcome = 1u, .reason = 128u},
        {.action = 23u, .caller = 3u, .outcome = 4u, .reason = 63u}
    };
    ev_head head = {.kind = EDITORIAL_POSTING_AUDITED, .len = sizeof(editorial_posting_audited), .seq = 1u};
    posting_ask_access *access;
    posting_ask_audit_open(test);
    access = posting_ask_bench_access();
    for (uint32_t idx = 0u; idx < 5u; idx++) {
        CHECK(test, posting_ask_fold(access, &head, &bad_events[idx]));
        CHECK_EQ_U64(test, posting_ask_audit_total(access), 0u);
        CHECK_EQ_U64(test, posting_ask_unapplied_count(access), idx + 1u);
        CHECK(test, posting_ask_audit_last(access) == NULL);
    }
    CHECK(test, posting_ask_fold(access, &head, &bad_events[5]));
    CHECK_EQ_U64(test, posting_ask_audit_total(access), 1u);
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 5u);
    CHECK(test, posting_ask_audit_last(access) != NULL);
}

static void t_posting_ask_audit_workers_kept(ctest_t *test) {
    editorial_posting_audited row = {.action = 0u, .caller = 4u, .outcome = 1u, .reason = 0u};
    ev_head head = {.kind = EDITORIAL_POSTING_AUDITED, .len = sizeof row, .seq = 1u};
    posting_ask_access *access;
    posting_ask_audit_open(test);
    access = posting_ask_bench_access();
    CHECK(test, posting_ask_fold(access, &head, &row));
    row.caller = 5u;
    CHECK(test, posting_ask_fold(access, &head, &row));
    CHECK_EQ_U64(test, posting_ask_audit_total(access), 2u);
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 0u);
}

static void t_posting_ask_audit_stored_rows_above_the_written_range(ctest_t *test) {
    editorial_posting_audited row = {.person = 5u, .action = 3u, .caller = 1u, .outcome = 2u};
    evtest_event event = {.kind = EDITORIAL_POSTING_AUDITED, .len = sizeof row, .payload = &row, .time_us = 1};
    evtest_kit *kit = &posting_ask_audit_bench_ref()->kit;
    const posting_ask_access *access = posting_ask_bench_access();
    posting_ask_audit_open(test);
    for (uint32_t reason = 0u; reason <= POSTING_REASON_READ_MAX; reason++) {
        row.reason = (uint8_t)reason;
        event.stored = true;
        CHECK_EQ_I64(test, evtest_kit_fold(kit, &event), EVTEST_OK);
        CHECK_EQ_U64(test, posting_ask_audit_last(access)->reason, reason);
    }
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 0u);
    CHECK_EQ_U64(test, posting_ask_audit_total(access), POSTING_REASON_READ_MAX + 1u);
}

static void t_posting_ask_audit_no_new_row_above_the_written_range(ctest_t *test) {
    editorial_posting_audited row = {.person = 5u, .action = 3u, .caller = 1u, .outcome = 2u, .reason = 63u};
    evtest_event event = {.kind = EDITORIAL_POSTING_AUDITED, .len = sizeof row, .payload = &row, .time_us = 1};
    evtest_kit *kit = &posting_ask_audit_bench_ref()->kit;
    posting_ask_audit_open(test);
    CHECK_EQ_I64(test, evtest_kit_fold(kit, &event), EVTEST_OK);
    row.reason = 64u;
    CHECK_EQ_I64(test, evtest_kit_fold(kit, &event), EVTEST_INVALID);
    CHECK_EQ_U64(test, posting_ask_audit_total(posting_ask_bench_access()), 1u);
}

static void t_posting_ask_audit_fold_bad_head_refused(ctest_t *test) {
    editorial_posting_approver_set approver = {.person = 5u, .enabled = 1u};
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof approver - 1u, .seq = 1u};
    posting_ask_access *access;
    posting_ask_audit_open(test);
    access = posting_ask_bench_access();
    CHECK(test, !posting_ask_fold(access, &head, &approver));
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 1u);
    head.kind = EDITORIAL_POSTING_EDITOR_SET;
    CHECK(test, !posting_ask_fold(access, &head, &approver));
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 2u);
    head.kind = EDITORIAL_POSTING_AUDITED;
    CHECK(test, !posting_ask_fold(access, &head, &approver));
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 3u);
    head.kind = 0u;
    head.len = sizeof approver;
    CHECK(test, !posting_ask_fold(access, &head, &approver));
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 4u);
    CHECK(test, !posting_ask_fold(NULL, &head, &approver));
    CHECK(test, !posting_ask_fold(access, NULL, &approver));
    CHECK(test, !posting_ask_fold(access, &head, NULL));
    CHECK_EQ_U64(test, posting_ask_unapplied_count(access), 4u);
}

static void t_posting_ask_audit_audited_ring_capacity(ctest_t *test) {
    editorial_posting_audited event = {.action = 1u, .caller = 1u, .outcome = 1u, .reason = 0u};
    ev_head head = {.kind = EDITORIAL_POSTING_AUDITED, .len = sizeof event, .seq = 1u};
    posting_ask_access *access;
    posting_ask_audit_open(test);
    access = posting_ask_bench_access();
    for (uint32_t idx = 1u; idx <= 65u; idx++) {
        event.person = idx;
        CHECK(test, posting_ask_fold(access, &head, &event));
    }
    CHECK_EQ_U64(test, posting_ask_audit_total(access), 65u);
    CHECK_EQ_U64(test, access->audit_count, 64u);
    CHECK_EQ_U64(test, access->audit_head, 1u);
    CHECK_EQ_U64(test, posting_ask_audit_last(access)->person, 65u);
}

CTEST_SUITE("posting_ask_audit_fold",
            {"approver_fold_refused", t_posting_ask_audit_approver_fold_refused},
            {"editor_fold_refused", t_posting_ask_audit_editor_fold_refused},
            {"audited_fold_refused", t_posting_ask_audit_audited_fold_refused},
            {"audited_workers_kept", t_posting_ask_audit_workers_kept},
            {"stored_rows_above_the_written_range", t_posting_ask_audit_stored_rows_above_the_written_range},
            {"no_new_row_above_the_written_range", t_posting_ask_audit_no_new_row_above_the_written_range},
            {"fold_bad_head_refused", t_posting_ask_audit_fold_bad_head_refused},
            {"audited_ring_capacity", t_posting_ask_audit_audited_ring_capacity})
