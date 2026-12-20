#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/consolelock/tests/kit.h"

static void cl_posix_test_expect_locked(ctest_t *test, uint8_t reason) {
    const cl_kit_state *state = consolelock_kit_state();
    CHECK_EQ_U64(test, state->total, 1u);
    CHECK(test, state->count > 0u);
    if (state->count == 0u) {
        return;
    }
    CHECK_EQ_I64(test, state->events[0].kind, CL_KIT_IN_LOCKED);
    consolelock_locked record;
    memcpy(&record, state->events[0].payload, sizeof record);
    CHECK_EQ_U64(test, record.reason, reason);
}

static void cl_posix_test_bind(ctest_t *test, const char *path) {
    consolelock_config cfg = {
        .host = &consolelock_kit.host,
        .stat_port = consolelock_posix_stat_port(),
        .kinds = {CL_KIT_SYSTEM, CL_KIT_OUT_PROBE, CL_KIT_IN_LOCKED, CL_KIT_IN_UNLOCKED},
        .lock_path = core_str_from_cstr(path),
        .expected_uid = 1000u,
    };
    consolelock_kit_reset(1000u, 1000u);
    CHECK(test, consolelock_kit_start(path));
    CHECK(test, consolelock_init(&consolelock_kit.probe, &cfg));
}

static void t_consolelock_posix_port_probes_and_fails_closed(ctest_t *test) {
    consolelock_stat_port port = consolelock_posix_stat_port();
    uint32_t owner_uid = 99u;
    CHECK(test, port.ops != NULL && port.ops->probe != NULL);
    CHECK(test, port.context == NULL);
    CHECK_EQ_I64(test, port.ops->probe(port.context, NULL, &owner_uid), CONSOLELOCK_STAT_IO);
    CHECK_EQ_U64(test, owner_uid, 0u);
    CHECK_EQ_I64(test, port.ops->probe(port.context, "", &owner_uid), CONSOLELOCK_STAT_IO);
    CHECK_EQ_I64(test, port.ops->probe(port.context, "consolelock_absent_probe_target", NULL), CONSOLELOCK_STAT_IO);
    CHECK_EQ_I64(test, port.ops->probe(port.context, "consolelock_absent_probe_target", &owner_uid),
                 CONSOLELOCK_STAT_MISSING);
    CHECK_EQ_I64(test, port.ops->probe(port.context, ".", &owner_uid), CONSOLELOCK_STAT_NOT_REGULAR);
}

static void t_consolelock_posix_port_missing_emits_unlocked(ctest_t *test) {
    consolelock_probe req = {.probe_num = 1u};
    cl_posix_test_bind(test, "consolelock_absent_probe_target");
    CHECK(test, consolelock_kit_deliver_raw(&req, sizeof req, false));
    CHECK(test, consolelock_kit_run());
    CHECK_EQ_U64(test, consolelock_kit_state()->total, 1u);
    CHECK_EQ_I64(test, consolelock_kit_state()->events[0].kind, CL_KIT_IN_UNLOCKED);
    CHECK(test, !consolelock_is_locked(&consolelock_kit.probe));
}

static void t_consolelock_posix_port_directory_locks_not_regular(ctest_t *test) {
    consolelock_probe req = {.probe_num = 2u};
    cl_posix_test_bind(test, ".");
    CHECK(test, consolelock_kit_deliver_raw(&req, sizeof req, false));
    CHECK(test, consolelock_kit_run());
    cl_posix_test_expect_locked(test, 4u);
    CHECK(test, consolelock_is_locked(&consolelock_kit.probe));
}

CTEST_SUITE("consolelock_posix",
            {"consolelock_posix_port_probes_and_fails_closed", t_consolelock_posix_port_probes_and_fails_closed},
            {"consolelock_posix_port_missing_emits_unlocked", t_consolelock_posix_port_missing_emits_unlocked},
            {"consolelock_posix_port_directory_locks_not_regular",
             t_consolelock_posix_port_directory_locks_not_regular})
