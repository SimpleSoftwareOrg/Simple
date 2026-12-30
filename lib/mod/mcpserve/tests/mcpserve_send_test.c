#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const uint16_t send_slots[MCPSERVE_ENVELOPE_SLOT_FIRST + 1] = {[MCPSERVE_ENVELOPE_SLOT_FIRST] = BENCH_REQUEST_1};

static bool possible_for(uint8_t caller) {
    const ev_view view = {.slots = send_slots, .slot_count = MCPSERVE_ENVELOPE_SLOT_FIRST + 1};
    const mcpserve_work work = {.view = &view, .table = mcpserve_bench_table()};
    const mcpserve_dispatch dispatch = {.conn = 5, .person = 41, .tool = MENU_KIOSK_PING, .caller = caller};
    return mcpserve_dispatch_possible(&work, &dispatch);
}

static void t_only_known_callers_are_sent_on(ctest_t *test) {
    menu_default(mcpserve_bench_table());
    CHECK(test, !possible_for(0));
    for (uint8_t caller = CALL_CALLER_PERSON; caller <= CALL_CALLER_MAX; caller++) CHECK(test, possible_for(caller));
    CHECK(test, !possible_for(CALL_CALLER_MAX + 1u));
    CHECK(test, !possible_for(UINT8_MAX));
}

CTEST_SUITE("mcpserve_send",
            {"only_known_callers_are_sent_on", t_only_known_callers_are_sent_on})
