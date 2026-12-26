#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

static posting_setup_bench setup_acc_bench;

static void posting_setup_acc_seed_default(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, posting_setup_bench_open(&setup_acc_bench));
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&setup_acc_bench, 1u, "Alice Owner",
                                                      "OWNER@Venue-Example.Test"), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&setup_acc_bench, 2u, "Bob Staff",
                                                      "staff@venue-example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_seed_owners(&setup_acc_bench, owners, 1u, 100), EVTEST_OK);
}

static void t_posting_setup_unseeded_owners_refuse_all(ctest_t *test) {
    editorial_setup_audited audit;
    CHECK(test, posting_setup_bench_open(&setup_acc_bench));
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&setup_acc_bench, 1u, "Alice Owner",
                                                      "owner@venue-example.test"), EVTEST_OK);
    for (uint16_t tool = 9u; tool <= 18u; tool++) {
        posting_setup_bench_call call = {.tool = tool, .caller = 1u, .person = 1u, .conn = tool, .args = "{}"};
        CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench, &call), EVTEST_OK);
        CHECK_EQ_U64(test, setup_acc_bench.has_reply, 1);
        CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
        CHECK(test, posting_setup_bench_audit(&setup_acc_bench, &audit));
        CHECK_EQ_U64(test, audit.outcome, 2);
        CHECK_EQ_U64(test, audit.reason, 2);
    }
    CHECK_EQ_U64(test, posting_setup_audit_total(posting_setup_bench_owners()), 10);
}

static void t_posting_setup_non_owner_and_callers_refused(ctest_t *test) {
    editorial_setup_audited audit;
    posting_setup_acc_seed_default(test);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 9u, .caller = 1u, .person = 2u,
                                                                           .conn = 1u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
    CHECK(test, posting_setup_bench_audit(&setup_acc_bench, &audit));
    CHECK_EQ_U64(test, audit.reason, 2);
    for (uint8_t caller = 2u; caller <= 3u; caller++) {
        CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                                   &(posting_setup_bench_call){.tool = 15u, .caller = caller,
                                                                               .person = 1u, .conn = caller,
                                                                               .args = "{\"missed_limit_s\":120}"}),
                     EVTEST_OK);
        CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
        CHECK(test, posting_setup_bench_audit(&setup_acc_bench, &audit));
        CHECK_EQ_U64(test, audit.reason, 1);
        CHECK_EQ_U64(test, posting_setup_bench_count(&setup_acc_bench, EDITORIAL_MISSED_LIMIT_SET), 0);
    }
}

static void t_posting_setup_audit_workers_kept(ctest_t *test) {
    static posting_setup_state owners;
    editorial_setup_audited row = {.action = 9u, .outcome = 1u};
    ev_head head = {.kind = EDITORIAL_SETUP_AUDITED, .len = sizeof row, .seq = 1u};
    memset(&owners, 0, sizeof owners);
    for (uint8_t caller = 4u; caller <= 6u; caller++) {
        row.caller = caller;
        (void)posting_setup_fold(&owners, &head, &row);
    }
    CHECK_EQ_U64(test, posting_setup_audit_total(&owners), 2u);
    CHECK_EQ_U64(test, posting_setup_unapplied_count(&owners), 1u);
}

static void t_posting_setup_case_insensitive_owner_and_removal(ctest_t *test) {
    posting_setup_acc_seed_default(test);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 15u, .caller = 1u, .person = 1u,
                                                                           .conn = 5u,
                                                                           .args = "{\"missed_limit_s\":120}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_acc_bench, EDITORIAL_MISSED_LIMIT_SET), 1);
    CHECK_EQ_I64(test, posting_setup_bench_remove_person(&setup_acc_bench, 1u, 200), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 15u, .caller = 1u, .person = 1u,
                                                                           .conn = 6u,
                                                                           .args = "{\"missed_limit_s\":180}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_acc_bench, EDITORIAL_MISSED_LIMIT_SET), 0);
}

static void t_posting_setup_passes_foreign_tools_and_audits_spare(ctest_t *test) {
    editorial_setup_audited audit;
    posting_setup_acc_seed_default(test);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 0u, .caller = 1u, .person = 1u,
                                                                           .conn = 1u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.has_reply, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_acc_bench, EDITORIAL_SETUP_AUDITED), 0);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 8u, .caller = 1u, .person = 1u,
                                                                           .conn = 2u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.has_reply, 0);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 19u, .caller = 1u, .person = 1u,
                                                                           .conn = 3u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.has_reply, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_acc_bench, EDITORIAL_SETUP_AUDITED), 0);
    (void)audit;
}

static void t_posting_setup_audit_rows_above_the_written_range(ctest_t *test) {
    editorial_setup_audited row = {.person = 1u, .action = 9u, .caller = 1u, .outcome = 2u, .reason = 64u};
    evtest_event event = {.kind = EDITORIAL_SETUP_AUDITED, .len = sizeof row, .payload = &row, .time_us = 1};
    const posting_setup_state *owners = posting_setup_bench_owners();
    CHECK(test, posting_setup_bench_open(&setup_acc_bench));
    CHECK_EQ_I64(test, evtest_kit_fold(&setup_acc_bench.kit, &event), EVTEST_INVALID);
    CHECK_EQ_U64(test, posting_setup_audit_total(owners), 0u);
    event.stored = true;
    for (uint32_t reason = 0u; reason <= POSTING_REASON_READ_MAX; reason++) {
        row.reason = (uint8_t)reason;
        CHECK_EQ_I64(test, evtest_kit_fold(&setup_acc_bench.kit, &event), EVTEST_OK);
        CHECK_EQ_U64(test, posting_setup_audit_total(owners), reason + 1u);
    }
    CHECK_EQ_U64(test, posting_setup_audit_last(owners)->reason, POSTING_REASON_READ_MAX);
    row.reason = POSTING_REASON_READ_MAX + 1u;
    CHECK_EQ_I64(test, evtest_kit_fold(&setup_acc_bench.kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, posting_setup_audit_total(owners), POSTING_REASON_READ_MAX + 1u);
}

static void t_posting_setup_sizes_and_email_change_revokes(ctest_t *test) {
    posting_setup_acc_seed_default(test);
    CHECK_EQ_U64(test, sizeof(posting_setup_person), 88);
    CHECK_EQ_U64(test, sizeof(posting_setup_state), 15152);
    CHECK_EQ_U64(test, sizeof(editorial_setup_audited), 56);
    CHECK_EQ_U64(test, sizeof(editorial_setup_show_wanted), 40);
    CHECK_EQ_U64(test, posting_setup_owner_count(posting_setup_bench_owners()), 1);
    CHECK_EQ_I64(test, posting_setup_bench_set_email(&setup_acc_bench, 1u, "moved@venue-example.test", 200),
                 EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 9u, .caller = 1u, .person = 1u,
                                                                           .conn = 7u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
    CHECK(test, posting_setup_bench_records_valid(&setup_acc_bench));
}

CTEST_SUITE("posting_setup_access",
            {"unseeded_owners_refuse_all", t_posting_setup_unseeded_owners_refuse_all},
            {"non_owner_and_callers_refused", t_posting_setup_non_owner_and_callers_refused},
            {"audit_workers_kept", t_posting_setup_audit_workers_kept},
            {"case_insensitive_owner_and_removal", t_posting_setup_case_insensitive_owner_and_removal},
            {"passes_foreign_tools_and_audits_spare", t_posting_setup_passes_foreign_tools_and_audits_spare},
            {"audit_rows_above_the_written_range", t_posting_setup_audit_rows_above_the_written_range},
            {"sizes_and_email_change_revokes", t_posting_setup_sizes_and_email_change_revokes})
