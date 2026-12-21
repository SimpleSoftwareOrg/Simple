#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

static desk_setup_bench desk_acc_bench;

static void desk_setup_acc_seed(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, desk_setup_bench_open(&desk_acc_bench));
    CHECK_EQ_I64(test, desk_setup_bench_add_person(&desk_acc_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, desk_setup_bench_add_person(&desk_acc_bench, 2u, "Staff", "staff@venue-example.test"),
                 EVTEST_OK);
    CHECK_EQ_I64(test, desk_setup_bench_seed_owners(&desk_acc_bench, owners, 1u, 100), EVTEST_OK);
}

static void t_desk_setup_unseeded_and_non_owners_refused(ctest_t *test) {
    assist_setup_audited audit;
    CHECK(test, desk_setup_bench_open(&desk_acc_bench));
    CHECK_EQ_I64(test, desk_setup_bench_add_person(&desk_acc_bench, 1u, "Owner", "owner@venue-example.test"),
                 EVTEST_OK);
    for (uint16_t tool = 3u; tool <= 7u; tool++) {
        CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_acc_bench,
                                                &(desk_setup_bench_call){.tool = tool, .caller = 1u, .person = 1u,
                                                                         .args = "{}"}), EVTEST_OK);
        CHECK_EQ_U64(test, desk_acc_bench.reply_error, 1);
        CHECK(test, desk_setup_bench_audit(&desk_acc_bench, &audit));
        CHECK_EQ_U64(test, audit.outcome, 2);
        CHECK_EQ_U64(test, audit.reason, 2);
    }
    desk_setup_acc_seed(test);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_acc_bench,
                                            &(desk_setup_bench_call){.tool = 6u, .caller = 2u, .person = 1u,
                                                                     .args = "{\"lease_minutes\":20}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_acc_bench.reply_error, 1);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_acc_bench, ASSIST_DESK_LEASE_MINUTES_SET), 0);
}

static void t_desk_setup_passes_foreign_tools_and_removal(ctest_t *test) {
    desk_setup_acc_seed(test);
    CHECK_EQ_U64(test, sizeof(desk_setup_person), 88);
    CHECK_EQ_U64(test, sizeof(desk_setup_state), 15144);
    CHECK_EQ_U64(test, sizeof(assist_setup_audited), 56);
    CHECK_EQ_U64(test, desk_setup_owner_count(desk_setup_bench_owners()), 1);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_acc_bench,
                                            &(desk_setup_bench_call){.tool = 0u, .caller = 1u, .person = 1u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_acc_bench.has_reply, 0);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_acc_bench,
                                            &(desk_setup_bench_call){.tool = 2u, .caller = 1u, .person = 1u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_acc_bench.has_reply, 0);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_acc_bench,
                                            &(desk_setup_bench_call){.tool = 8u, .caller = 1u, .person = 1u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_acc_bench.has_reply, 0);
    CHECK_EQ_I64(test, desk_setup_bench_remove_person(&desk_acc_bench, 1u, 200), EVTEST_OK);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_acc_bench,
                                            &(desk_setup_bench_call){.tool = 3u, .caller = 1u, .person = 1u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_acc_bench.reply_error, 1);
    CHECK(test, desk_setup_bench_records_valid(&desk_acc_bench));
}

CTEST_SUITE("desk_setup_access",
            {"unseeded_and_non_owners_refused", t_desk_setup_unseeded_and_non_owners_refused},
            {"passes_foreign_tools_and_removal", t_desk_setup_passes_foreign_tools_and_removal})
