#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/consolelock/tests/kit.h"

static void cl_expect_locked(ctest_t *test, uint32_t idx, uint64_t probe_num, uint8_t reason) {
    const cl_kit_state *state = consolelock_kit_state();
    CHECK(test, idx < state->count);
    if (idx >= state->count) {
        return;
    }
    CHECK_EQ_I64(test, state->events[idx].kind, CL_KIT_IN_LOCKED);
    consolelock_locked record;
    memcpy(&record, state->events[idx].payload, sizeof record);
    CHECK_EQ_U64(test, record.probe_num, probe_num);
    CHECK_EQ_U64(test, record.reason, reason);
}

static void cl_expect_unlocked(ctest_t *test, uint32_t idx, uint64_t probe_num) {
    const cl_kit_state *state = consolelock_kit_state();
    CHECK(test, idx < state->count);
    if (idx >= state->count) {
        return;
    }
    CHECK_EQ_I64(test, state->events[idx].kind, CL_KIT_IN_UNLOCKED);
    consolelock_unlocked record;
    memcpy(&record, state->events[idx].payload, sizeof record);
    CHECK_EQ_U64(test, record.probe_num, probe_num);
}

static void t_consolelock_emits_once_at_start_and_only_on_change(ctest_t *test) {
    const unsigned char body[4] = {1u, 2u, 3u, 4u};
    consolelock_kit_reset(1000u, 1000u);
    CHECK(test, consolelock_kit_start("console.lock"));
    CHECK(test, consolelock_is_locked(&consolelock_kit.probe));
    CHECK(test, consolelock_kit_push_probe(1u));
    CHECK(test, consolelock_kit_push_probe(2u));
    consolelock_kit_turn();
    CHECK_EQ_U64(test, consolelock_kit_state()->total, 1u);
    cl_expect_unlocked(test, 0u, 1u);
    CHECK(test, !consolelock_is_locked(&consolelock_kit.probe));
    consolelock_kit_create_file("console.lock", body, sizeof body);
    CHECK(test, consolelock_kit_push_probe(3u));
    CHECK(test, consolelock_kit_push_probe(4u));
    consolelock_kit_turn();
    CHECK_EQ_U64(test, consolelock_kit_state()->total, 2u);
    cl_expect_locked(test, 1u, 3u, 1u);
    CHECK(test, consolelock_is_locked(&consolelock_kit.probe));
    consolelock_kit_remove_file("console.lock");
    CHECK(test, consolelock_kit_push_probe(5u));
    consolelock_kit_turn();
    CHECK_EQ_U64(test, consolelock_kit_state()->total, 3u);
    cl_expect_unlocked(test, 2u, 5u);
}

static void t_consolelock_fails_closed_on_every_error(ctest_t *test) {
    const unsigned char body[2] = {9u, 8u};
    consolelock_kit_reset(1000u, 1000u);
    CHECK(test, consolelock_kit_start("console.lock"));
    consolelock_kit.ovr = CL_OVR_PERM;
    CHECK(test, consolelock_kit_push_probe(1u));
    consolelock_kit_turn();
    consolelock_kit.ovr = CL_OVR_SYMLINK;
    CHECK(test, consolelock_kit_push_probe(2u));
    consolelock_kit_turn();
    consolelock_kit.ovr = CL_OVR_NOT_REGULAR;
    CHECK(test, consolelock_kit_push_probe(3u));
    consolelock_kit_turn();
    consolelock_kit.ovr = CL_OVR_NONE;
    consolelock_kit.sim_uid = 2000u;
    consolelock_kit_create_file("console.lock", body, sizeof body);
    CHECK(test, consolelock_kit_push_probe(4u));
    consolelock_kit_turn();
    CHECK(test, simfs_fault(&consolelock_kit.lock_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1u}));
    (void)simfs_remove(&consolelock_kit.lock_fs, core_str_from_cstr("console.lock"));
    CHECK(test, consolelock_kit_push_probe(5u));
    consolelock_kit_turn();
    CHECK_EQ_U64(test, consolelock_kit_state()->total, 5u);
    cl_expect_locked(test, 0u, 1u, 2u);
    cl_expect_locked(test, 1u, 2u, 3u);
    cl_expect_locked(test, 2u, 3u, 4u);
    cl_expect_locked(test, 3u, 4u, 5u);
    cl_expect_locked(test, 4u, 5u, 6u);
}

static void t_consolelock_ignores_again_and_bad_config(ctest_t *test) {
    consolelock_probe req = {.probe_num = 7u};
    consolelock_kit_reset(1000u, 1000u);
    CHECK(test, !consolelock_init(NULL, NULL));
    CHECK(test, !consolelock_kit_start(""));
    CHECK(test, consolelock_kit_start("console.lock"));
    CHECK(test, consolelock_kit_deliver_raw(&req, sizeof req, true));
    CHECK_EQ_U64(test, consolelock_kit.probe_calls, 0u);
    CHECK(test, consolelock_kit_deliver_raw(&req, 2u, false));
    CHECK(test, consolelock_kit_run());
    cl_expect_locked(test, 0u, 0u, 6u);
}

static void t_consolelock_classify_unknown_stat_fails_closed(ctest_t *test) {
    uint8_t reason = 0u;
    CHECK(test, !consolelock_classify(CONSOLELOCK_STAT_MISSING, 0u, 1000u, &reason));
    CHECK_EQ_U64(test, reason, 0u);
    CHECK(test, consolelock_classify((consolelock_stat_rc)99, 1000u, 1000u, &reason));
    CHECK_EQ_U64(test, reason, 6u);
    CHECK(test, consolelock_classify(CONSOLELOCK_STAT_REGULAR, 1000u, 1000u, &reason));
    CHECK_EQ_U64(test, reason, 1u);
}

static void t_consolelock_same_error_emits_once_and_start_locked_emits(ctest_t *test) {
    const unsigned char body[6] = {1u, 2u, 3u, 4u, 5u, 6u};
    consolelock_kit_reset(1000u, 1000u);
    consolelock_kit_create_file("console.lock", body, sizeof body);
    CHECK(test, consolelock_kit_start("console.lock"));
    CHECK(test, consolelock_kit_push_probe(10u));
    CHECK(test, consolelock_kit_push_probe(11u));
    consolelock_kit_turn();
    CHECK_EQ_U64(test, consolelock_kit_state()->total, 1u);
    cl_expect_locked(test, 0u, 10u, 1u);
    consolelock_kit.ovr = CL_OVR_PERM;
    CHECK(test, consolelock_kit_push_probe(12u));
    CHECK(test, consolelock_kit_push_probe(13u));
    consolelock_kit_turn();
    CHECK_EQ_U64(test, consolelock_kit_state()->total, 2u);
    cl_expect_locked(test, 1u, 12u, 2u);
}

CTEST_SUITE("consolelock",
            {"consolelock_emits_once_at_start_and_only_on_change",
             t_consolelock_emits_once_at_start_and_only_on_change},
            {"consolelock_fails_closed_on_every_error", t_consolelock_fails_closed_on_every_error},
            {"consolelock_ignores_again_and_bad_config", t_consolelock_ignores_again_and_bad_config},
            {"consolelock_classify_unknown_stat_fails_closed", t_consolelock_classify_unknown_stat_fails_closed},
            {"consolelock_same_error_emits_once_and_start_locked_emits",
             t_consolelock_same_error_emits_once_and_start_locked_emits})
