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
    for (uint16_t tool = 10u; tool <= 19u; tool++) {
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
                                               &(posting_setup_bench_call){.tool = 10u, .caller = 1u, .person = 2u,
                                                                           .conn = 1u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
    CHECK(test, posting_setup_bench_audit(&setup_acc_bench, &audit));
    CHECK_EQ_U64(test, audit.reason, 2);
    for (uint8_t caller = 2u; caller <= 3u; caller++) {
        CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                                   &(posting_setup_bench_call){.tool = 16u, .caller = caller,
                                                                               .person = 1u, .conn = caller,
                                                                               .args = "{\"missed_limit_s\":120}"}),
                     EVTEST_OK);
        CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
        CHECK(test, posting_setup_bench_audit(&setup_acc_bench, &audit));
        CHECK_EQ_U64(test, audit.reason, 1);
        CHECK_EQ_U64(test, posting_setup_bench_count(&setup_acc_bench, EDITORIAL_MISSED_LIMIT_SET), 0);
    }
}

static void t_posting_setup_case_insensitive_owner_and_removal(ctest_t *test) {
    posting_setup_acc_seed_default(test);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 16u, .caller = 1u, .person = 1u,
                                                                           .conn = 5u,
                                                                           .args = "{\"missed_limit_s\":120}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_acc_bench, EDITORIAL_MISSED_LIMIT_SET), 1);
    CHECK_EQ_I64(test, posting_setup_bench_remove_person(&setup_acc_bench, 1u, 200), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 16u, .caller = 1u, .person = 1u,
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
                                               &(posting_setup_bench_call){.tool = 9u, .caller = 1u, .person = 1u,
                                                                           .conn = 2u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.has_reply, 0);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 20u, .caller = 1u, .person = 1u,
                                                                           .conn = 3u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
    CHECK(test, posting_setup_bench_audit(&setup_acc_bench, &audit));
    CHECK_EQ_U64(test, audit.action, 20);
    CHECK_EQ_U64(test, audit.outcome, 2);
}

static void t_posting_setup_sizes_and_email_change_revokes(ctest_t *test) {
    posting_setup_acc_seed_default(test);
    CHECK_EQ_U64(test, sizeof(posting_setup_person), 88);
    CHECK_EQ_U64(test, sizeof(posting_setup_state), 15144);
    CHECK_EQ_U64(test, sizeof(editorial_setup_audited), 56);
    CHECK_EQ_U64(test, sizeof(editorial_setup_show_wanted), 40);
    CHECK_EQ_U64(test, posting_setup_owner_count(posting_setup_bench_owners()), 1);
    CHECK_EQ_I64(test, posting_setup_bench_set_email(&setup_acc_bench, 1u, "moved@venue-example.test", 200),
                 EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_acc_bench,
                                               &(posting_setup_bench_call){.tool = 10u, .caller = 1u, .person = 1u,
                                                                           .conn = 7u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, setup_acc_bench.reply_error, 1);
    CHECK(test, posting_setup_bench_records_valid(&setup_acc_bench));
}

CTEST_SUITE("posting_setup_access",
            {"unseeded_owners_refuse_all", t_posting_setup_unseeded_owners_refuse_all},
            {"non_owner_and_callers_refused", t_posting_setup_non_owner_and_callers_refused},
            {"case_insensitive_owner_and_removal", t_posting_setup_case_insensitive_owner_and_removal},
            {"passes_foreign_tools_and_audits_spare", t_posting_setup_passes_foreign_tools_and_audits_spare},
            {"sizes_and_email_change_revokes", t_posting_setup_sizes_and_email_change_revokes})
