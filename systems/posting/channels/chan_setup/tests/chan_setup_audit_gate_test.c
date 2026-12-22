#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_bench chan_setup_audit_gate_bench;
static chan_setup_audit_snapshot chan_setup_audit_gate_before;

static void t_chan_setup_audit_gate_unseeded_owner_refused_all_tools(ctest_t *test) {
    uint16_t tool;
    CHECK(test, chan_setup_bench_open(&chan_setup_audit_gate_bench));
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_setup_audit_gate_bench, 1u, "Owner",
                                                   "owner@venue-example.test"), EVTEST_OK);
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    for (tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_gate_bench, tool, "{}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 2u);
    }
}

static void t_chan_setup_audit_gate_non_owner_refused_all_tools(ctest_t *test) {
    uint16_t tool;
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_setup_audit_gate_bench, 2u, "Staff",
                                                   "staff@venue-example.test"), EVTEST_OK);
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    for (tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_person(&chan_setup_audit_gate_bench, tool, 2u, "{}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 2u);
    }
}

static void t_chan_setup_audit_gate_removed_owner_refused_all_tools(ctest_t *test) {
    uint16_t tool;
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    CHECK_EQ_I64(test, chan_setup_bench_remove_person(&chan_setup_audit_gate_bench, 1u, 200), EVTEST_OK);
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    for (tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_gate_bench, tool, "{}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 2u);
    }
}

static void t_chan_setup_audit_gate_desk_caller_refused_all_tools(ctest_t *test) {
    uint16_t tool;
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    for (tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_caller(&chan_setup_audit_gate_bench, tool, 2u, "{}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 1u);
    }
}

static void t_chan_setup_audit_gate_service_caller_refused_all_tools(ctest_t *test) {
    uint16_t tool;
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    for (tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_caller(&chan_setup_audit_gate_bench, tool, 3u, "{}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 1u);
    }
}

static void t_chan_setup_audit_gate_person_zero_refused_all_tools(ctest_t *test) {
    uint16_t tool;
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    for (tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_person(&chan_setup_audit_gate_bench, tool, 0u, "{}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 1u);
    }
}

static void t_chan_setup_audit_status_active_owner_allowed(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_gate_bench, 3u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_gate_bench, 6u);
}

static void t_chan_setup_audit_status_reader_allowed(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_setup_audit_gate_bench, 2u, "Staff",
                                                   "staff@venue-example.test"), EVTEST_OK);
    chan_setup_bench_content()->roles[0] = (posting_content_role){.person = 2u, .role = 1u, .used = 1u};
    CHECK_EQ_I64(test, chan_setup_audit_ask_person(&chan_setup_audit_gate_bench, 3u, 2u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_gate_bench, 6u);
}

static void t_chan_setup_audit_status_below_reader_refused(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_setup_audit_gate_bench, 2u, "Staff",
                                                   "staff@venue-example.test"), EVTEST_OK);
    chan_setup_bench_content()->roles[0] = (posting_content_role){.person = 2u, .role = 0u, .used = 1u};
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_person(&chan_setup_audit_gate_bench, 3u, 2u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 2u);
}

static void t_chan_setup_audit_status_removed_reader_refused(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    CHECK_EQ_I64(test, chan_setup_bench_add_person(&chan_setup_audit_gate_bench, 2u, "Staff",
                                                   "staff@venue-example.test"), EVTEST_OK);
    chan_setup_bench_content()->roles[0] = (posting_content_role){.person = 2u, .role = 1u, .used = 1u};
    CHECK_EQ_I64(test, chan_setup_bench_remove_person(&chan_setup_audit_gate_bench, 2u, 200), EVTEST_OK);
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_person(&chan_setup_audit_gate_bench, 3u, 2u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 2u);
}

static void t_chan_setup_audit_status_person_above_cap_reader_refused(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    chan_setup_bench_content()->roles[0] = (posting_content_role){.person = 129u, .role = 1u, .used = 1u};
    chan_setup_audit_mark(&chan_setup_audit_gate_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_person(&chan_setup_audit_gate_bench, 3u, 129u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_gate_bench, &chan_setup_audit_gate_before, 2u);
}

static void t_chan_setup_audit_every_handled_call_writes_one_audit(ctest_t *test) {
    static const char *const cases[] = {
        "{}",
        "{\"channel\":1,\"enabled\":false}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1}",
        "{}"
    };
    static const uint8_t settings[] = {1u, 2u, 3u, 6u};
    uint16_t tool;
    chan_setup_audit_open(test, &chan_setup_audit_gate_bench);
    for (tool = 0u; tool < 4u; tool++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_gate_bench, tool, cases[tool]),
                     EVTEST_OK);
        chan_setup_audit_expect_allowed(test, &chan_setup_audit_gate_bench, settings[tool]);
    }
}

CTEST_SUITE("chan_setup_audit_gate",
            {"gate_unseeded_owner_refused_all_tools",
             t_chan_setup_audit_gate_unseeded_owner_refused_all_tools},
            {"gate_non_owner_refused_all_tools", t_chan_setup_audit_gate_non_owner_refused_all_tools},
            {"gate_removed_owner_refused_all_tools", t_chan_setup_audit_gate_removed_owner_refused_all_tools},
            {"gate_desk_caller_refused_all_tools", t_chan_setup_audit_gate_desk_caller_refused_all_tools},
            {"gate_service_caller_refused_all_tools", t_chan_setup_audit_gate_service_caller_refused_all_tools},
            {"gate_person_zero_refused_all_tools", t_chan_setup_audit_gate_person_zero_refused_all_tools},
            {"status_active_owner_allowed", t_chan_setup_audit_status_active_owner_allowed},
            {"status_reader_allowed", t_chan_setup_audit_status_reader_allowed},
            {"status_below_reader_refused", t_chan_setup_audit_status_below_reader_refused},
            {"status_removed_reader_refused", t_chan_setup_audit_status_removed_reader_refused},
            {"status_person_above_cap_reader_refused",
             t_chan_setup_audit_status_person_above_cap_reader_refused},
            {"every_handled_call_writes_one_audit", t_chan_setup_audit_every_handled_call_writes_one_audit})
