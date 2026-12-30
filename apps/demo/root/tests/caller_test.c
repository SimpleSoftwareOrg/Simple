#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { TALLY_NUMBER = KIT_TALLY + 1, WRITES = 4, QUIET_MS = 30000, NO_WAIT_MS = 100 };

static uint32_t parallel_call(uint64_t at_ms) {
    return demo_root_kit_post(at_ms, NULL, "caller02", kit_tool_body("show", "\"counter\":64"));
}

static bool shown(uint32_t client) {
    return kit_tool_answered(client, "show", "\"counter\":64", "Counter 64 is 0.\n");
}

static void check_member(ctest_t *test) {
    const counts_members_book *book = kit_members();
    CHECK(test, book != NULL && book->count == 1 && book->members[0].person == 1);
}

static void t_a_new_caller_is_added_once_for_two_parallel_calls(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    CHECK(test, kit_serving(&demo_root_config));
    first = parallel_call(hostsim_now(&kit_sim));
    second = parallel_call(hostsim_now(&kit_sim));
    CHECK(test, kit_quiet() && shown(first) && shown(second));
    check_member(test);
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_ASK), 2);
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_KNOWN), 2);
    CHECK_EQ_I64(test, hostsim_start(&kit_sim), HOSTSIM_RUNNING);
    first = parallel_call(hostsim_now(&kit_sim));
    CHECK(test, kit_quiet() && shown(first));
    check_member(test);
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_ASK), 2);
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_KNOWN), 3);
    CHECK(test, kit_replays_same());
}

static bool four_writes_answered(const char *caller, uint32_t counter) {
    uint32_t clients[WRITES];
    uint64_t now = hostsim_now(&kit_sim);
    char arguments[64];
    (void)snprintf(arguments, sizeof arguments, "\"counter\":%" PRIu32 ",\"amount\":1", counter);
    for (uint32_t index = 0; index < WRITES; index++) {
        clients[index] = demo_root_kit_post(now, NULL, caller, kit_tool_body("add", arguments));
        if (clients[index] == 0) return false;
    }
    if (hostsim_run_for(&kit_sim, NO_WAIT_MS) != HOSTSIM_RUNNING) return false;
    for (uint32_t index = 0; index < WRITES; index++) {
        if (!hostsim_settled(&kit_sim, clients[index]) || kit_status_of(clients[index]) != 200) return false;
    }
    return kit_total(counter) == WRITES;
}

static void t_four_writes_at_once_wait_for_no_tick(ctest_t *test) {
    CHECK(test, kit_serving(&demo_root_config));
    CHECK(test, four_writes_answered("caller02", 1));
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, QUIET_MS), HOSTSIM_RUNNING);
    CHECK(test, four_writes_answered("caller01", 2));
    CHECK(test, kit_stopped());
    CHECK_EQ_I64(test, hostsim_start(&kit_sim), HOSTSIM_RUNNING);
    CHECK(test, four_writes_answered("caller02", 3));
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

CTEST_SUITE("caller", {"four_writes_at_once_wait_for_no_tick", t_four_writes_at_once_wait_for_no_tick},
                      {"a_new_caller_is_added_once_for_two_parallel_calls",
                       t_a_new_caller_is_added_once_for_two_parallel_calls})
