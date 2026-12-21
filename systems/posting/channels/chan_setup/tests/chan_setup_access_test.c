#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_bench.h"

static chan_setup_bench chan_acc_bench;

static void chan_setup_acc_seed(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, chan_setup_bench_open(&chan_acc_bench));
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_acc_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_acc_bench, 2u, "Staff", "staff@venue-example.test"),
                 EVTEST_OK);
    CHECK_EQ_I64(test, chan_setup_bench_seed_owners(&chan_acc_bench, owners, 1u, 100), EVTEST_OK);
}

static void t_chan_setup_unseeded_and_non_owners_refused(ctest_t *test) {
    channels_setup_audited audit;
    CHECK(test, chan_setup_bench_open(&chan_acc_bench));
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_acc_bench, 1u, "Owner", "owner@venue-example.test"),
                 EVTEST_OK);
    for (uint16_t tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                                &(chan_setup_bench_call){.tool = tool, .caller = 1u, .person = 1u,
                                                                         .args = "{}"}), EVTEST_OK);
        CHECK_EQ_U64(test, chan_acc_bench.reply_error, 1);
        CHECK(test, chan_setup_bench_audit(&chan_acc_bench, &audit));
        CHECK_EQ_U64(test, audit.outcome, 2);
        CHECK_EQ_U64(test, audit.reason, 2);
    }
    chan_setup_acc_seed(test);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                            &(chan_setup_bench_call){.tool = 1u, .caller = 2u, .person = 1u,
                                                                     .args = "{\"channel\":1,\"enabled\":false}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, chan_acc_bench.reply_error, 1);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_acc_bench, CHANNELS_SWITCH_SET), 0);
}

static void t_chan_setup_removal_and_sizes(ctest_t *test) {
    chan_setup_acc_seed(test);
    CHECK_EQ_U64(test, sizeof(chan_setup_person), 88);
    CHECK_EQ_U64(test, sizeof(chan_setup_state), 15144);
    CHECK_EQ_U64(test, sizeof(channels_setup_audited), 56);
    CHECK_EQ_U64(test, chan_setup_owner_count(chan_setup_bench_owners()), 1);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                            &(chan_setup_bench_call){.tool = 1u, .caller = 1u, .person = 2u,
                                                                     .args = "{\"channel\":1,\"enabled\":false}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, chan_acc_bench.reply_error, 1);
    CHECK_EQ_I64(test, chan_setup_bench_remove_person(&chan_acc_bench, 1u, 200), EVTEST_OK);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                            &(chan_setup_bench_call){.tool = 1u, .caller = 1u, .person = 1u,
                                                                     .args = "{\"channel\":1,\"enabled\":false}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, chan_acc_bench.reply_error, 1);
    CHECK(test, chan_setup_bench_records_valid(&chan_acc_bench));
}


static void t_chan_setup_status_allows_owner_and_reader_only(ctest_t *test) {
    chan_setup_acc_seed(test);
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_acc_bench, 2u, "Staff", "staff@venue-example.test"),
                 EVTEST_OK);
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_acc_bench, 3u, "Guest", "guest@venue-example.test"),
                 EVTEST_OK);
    chan_setup_bench_content()->roles[0] = (posting_content_role){
        .person = 2u, .role = POSTING_ROLE_READER, .used = 1u};
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                            &(chan_setup_bench_call){.tool = 3u, .caller = 1u, .person = 1u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_acc_bench.reply_error, 0);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                            &(chan_setup_bench_call){.tool = 3u, .caller = 1u, .person = 2u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_acc_bench.reply_error, 0);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                            &(chan_setup_bench_call){.tool = 3u, .caller = 1u, .person = 3u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_acc_bench.reply_error, 1);
    CHECK_EQ_I64(test, chan_setup_bench_ask(&chan_acc_bench,
                                            &(chan_setup_bench_call){.tool = 3u, .caller = 2u, .person = 1u,
                                                                     .args = "{}"}), EVTEST_OK);
    CHECK_EQ_U64(test, chan_acc_bench.reply_error, 1);
}

CTEST_SUITE("chan_setup_access",
            {"unseeded_and_non_owners_refused", t_chan_setup_unseeded_and_non_owners_refused},
            {"removal_and_sizes", t_chan_setup_removal_and_sizes},
            {"status_allows_owner_and_reader_only", t_chan_setup_status_allows_owner_and_reader_only})
