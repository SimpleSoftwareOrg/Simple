#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

enum { CRASH_POINTS = 24, CRASH_TURNS = 4 };

static void t_a_start_delivered_again_is_answered_unknown(ctest_t *test) {
    proc_start_wanted request = {.starts = 1u, .run_id = 60u, .wall_limit_ms = 1000u, .program_bytes = 4u};
    proc_unknown answer;
    CHECK(test, procd_kit_ready());
    uint64_t seq = procd_kit_deliver(KIT_OUT_START, &request, sizeof request, true);
    CHECK(test, seq != 0u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_copy(KIT_IN_UNKNOWN, 60u, &answer, sizeof answer));
    CHECK_EQ_U64(test, answer.request_seq, seq);
    CHECK_EQ_U64(test, answer.request_kind, KIT_OUT_START);
    CHECK_EQ_U64(test, answer.reason, PROC_UNKNOWN_AGAIN);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 0u);
    CHECK_EQ_U64(test, procd_kit.opens, 0u);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_REFUSED), 0u);
}

static void t_a_kill_delivered_again_is_answered_unknown_and_sends_nothing(ctest_t *test) {
    proc_kill_wanted request = {.run_id = 61u, .grace_ms = 0u, .reason = PROC_KILL_CANCEL};
    proc_unknown answer;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(61u, KIT_HANG, KIT_WALL_MS));
    uint64_t seq = procd_kit_deliver(KIT_OUT_KILL, &request, sizeof request, true);
    CHECK(test, seq != 0u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_copy(KIT_IN_UNKNOWN, 61u, &answer, sizeof answer));
    CHECK_EQ_U64(test, answer.request_seq, seq);
    CHECK_EQ_U64(test, answer.request_kind, KIT_OUT_KILL);
    CHECK_EQ_U64(test, answer.reason, PROC_UNKNOWN_AGAIN);
    CHECK(test, procd_kit_find(KIT_IN_KILLED, 61u) == NULL);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 1u);
}

static void crash_and_reopen(ctest_t *test, uint64_t step) {
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_ask(70u, KIT_HANG, KIT_WALL_MS));
    CHECK(test, simfs_fault(&procd_kit.event_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
    (void)procd_kit_turns(CRASH_TURNS);
    CHECK(test, simfs_revive(&procd_kit.event_fs));
    CHECK(test, procd_kit_reopen());
    (void)procd_kit_turns(KIT_CYCLE_TURNS);
}

static void t_every_crash_point_starts_the_child_at_most_once(ctest_t *test) {
    uint32_t unknowns = 0;
    uint32_t survivors = 0;
    for (uint64_t step = 1; step <= CRASH_POINTS; step++) {
        crash_and_reopen(test, step);
        CHECK(test, simproc_starts(&procd_kit.world, "/sim/bin/hang") <= 1u);
        CHECK(test, procd_kit_count(KIT_IN_STARTED) <= 1u);
        unknowns += procd_kit_find(KIT_IN_UNKNOWN, 70u) != NULL ? 1u : 0u;
        survivors += procd_kit_find(KIT_IN_STARTED, 70u) != NULL ? 1u : 0u;
    }
    CHECK(test, unknowns > 0u);
    CHECK(test, survivors > 0u);
}

CTEST_SUITE("procd_again",
            {"a_start_delivered_again_is_answered_unknown", t_a_start_delivered_again_is_answered_unknown},
            {"a_kill_delivered_again_is_answered_unknown_and_sends_nothing",
             t_a_kill_delivered_again_is_answered_unknown_and_sends_nothing},
            {"every_crash_point_starts_the_child_at_most_once", t_every_crash_point_starts_the_child_at_most_once})
