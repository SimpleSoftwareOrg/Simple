#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_bench chan_setup_audit_envelope_bench;
static chan_setup_audit_snapshot chan_setup_audit_envelope_before;

static call_request chan_setup_audit_envelope_base(void) {
    call_request request = {0};
    request.ticket.conn = 11u;
    request.ticket.person = 1u;
    request.ticket.tool = 0u;
    request.ticket.caller = 1u;
    request.starts = 100u;
    request.address.system = 7u;
    request.address.slot = 2u;
    request.args_bytes = 2u;
    return request;
}

static void t_chan_setup_audit_envelope_caller_zero_and_six_silent(ctest_t *test) {
    static const uint8_t callers[] = {0u, 6u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    for (index = 0u; index < sizeof callers / sizeof callers[0]; index++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_caller(&chan_setup_audit_envelope_bench, 0u, callers[index], "{}"),
                     EVTEST_INVALID);
        chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench,
                                       &chan_setup_audit_envelope_before);
    }
}

static void t_chan_setup_audit_envelope_workers_silent(ctest_t *test) {
    static const uint8_t callers[] = {4u, 5u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    for (index = 0u; index < sizeof callers / sizeof callers[0]; index++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_caller(&chan_setup_audit_envelope_bench, 0u, callers[index], "{}"),
                     EVTEST_OK);
        chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench,
                                       &chan_setup_audit_envelope_before);
    }
}

static void t_chan_setup_audit_envelope_reserved_ticket_silent(ctest_t *test) {
    call_request request = chan_setup_audit_envelope_base();
    request.ticket.reserved = 1u;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"), EVTEST_INVALID);
    chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench, &chan_setup_audit_envelope_before);
}

static void t_chan_setup_audit_envelope_tool_above_max_silent(ctest_t *test) {
    call_request request = chan_setup_audit_envelope_base();
    request.ticket.tool = 160u;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"), EVTEST_INVALID);
    chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench, &chan_setup_audit_envelope_before);
}

static void t_chan_setup_audit_envelope_args_bytes_above_max_silent(ctest_t *test) {
    call_request request = chan_setup_audit_envelope_base();
    request.args_bytes = 65473u;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"), EVTEST_INVALID);
    chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench, &chan_setup_audit_envelope_before);
}

static void t_chan_setup_audit_envelope_args_bytes_mismatch_silent(ctest_t *test) {
    call_request request = chan_setup_audit_envelope_base();
    request.args_bytes = 3u;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"), EVTEST_INVALID);
    chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench, &chan_setup_audit_envelope_before);
}

static void t_chan_setup_audit_envelope_address_system_out_of_range_silent(ctest_t *test) {
    static const uint16_t systems[] = {0u, 17u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    for (index = 0u; index < sizeof systems / sizeof systems[0]; index++) {
        call_request request = chan_setup_audit_envelope_base();
        request.address.system = systems[index];
        CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"),
                     EVTEST_INVALID);
        chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench,
                                       &chan_setup_audit_envelope_before);
    }
}

static void t_chan_setup_audit_envelope_address_system_other_silent(ctest_t *test) {
    call_request request = chan_setup_audit_envelope_base();
    request.address.system = 8u;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"), EVTEST_OK);
    chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench, &chan_setup_audit_envelope_before);
}

static void t_chan_setup_audit_envelope_address_slot_zero_silent(ctest_t *test) {
    call_request request = chan_setup_audit_envelope_base();
    request.address.slot = 0u;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"), EVTEST_INVALID);
    chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench, &chan_setup_audit_envelope_before);
}

static void t_chan_setup_audit_envelope_address_slot_other_silent(ctest_t *test) {
    static const uint16_t slots[] = {1u, 3u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    for (index = 0u; index < sizeof slots / sizeof slots[0]; index++) {
        call_request request = chan_setup_audit_envelope_base();
        request.address.slot = slots[index];
        CHECK_EQ_I64(test, chan_setup_audit_ask_raw(&chan_setup_audit_envelope_bench, &request, "{}"), EVTEST_OK);
        chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench,
                                       &chan_setup_audit_envelope_before);
    }
}

static void t_chan_setup_audit_action_above_tools_refused_bad_args(ctest_t *test) {
    static const uint16_t tools[] = {5u, 159u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    for (index = 0u; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_envelope_bench, tools[index], "{}"),
                     EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_envelope_bench,
                                        &chan_setup_audit_envelope_before, 3u);
    }
}

static void t_chan_setup_audit_the_key_list_tool_is_left_to_its_own_module(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_envelope_bench);
    chan_setup_audit_mark(&chan_setup_audit_envelope_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_envelope_bench, 4u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_silent(test, &chan_setup_audit_envelope_bench, &chan_setup_audit_envelope_before);
}

CTEST_SUITE("chan_setup_audit_envelope",
            {"envelope_caller_zero_and_six_silent", t_chan_setup_audit_envelope_caller_zero_and_six_silent},
            {"envelope_workers_silent", t_chan_setup_audit_envelope_workers_silent},
            {"envelope_reserved_ticket_silent", t_chan_setup_audit_envelope_reserved_ticket_silent},
            {"envelope_tool_above_max_silent", t_chan_setup_audit_envelope_tool_above_max_silent},
            {"envelope_args_bytes_above_max_silent", t_chan_setup_audit_envelope_args_bytes_above_max_silent},
            {"envelope_args_bytes_mismatch_silent", t_chan_setup_audit_envelope_args_bytes_mismatch_silent},
            {"envelope_address_system_out_of_range_silent",
             t_chan_setup_audit_envelope_address_system_out_of_range_silent},
            {"envelope_address_system_other_silent",
             t_chan_setup_audit_envelope_address_system_other_silent},
            {"envelope_address_slot_zero_silent", t_chan_setup_audit_envelope_address_slot_zero_silent},
            {"envelope_address_slot_other_silent", t_chan_setup_audit_envelope_address_slot_other_silent},
            {"action_above_tools_refused_bad_args", t_chan_setup_audit_action_above_tools_refused_bad_args},
            {"the_key_list_tool_is_left_to_its_own_module",
             t_chan_setup_audit_the_key_list_tool_is_left_to_its_own_module})
