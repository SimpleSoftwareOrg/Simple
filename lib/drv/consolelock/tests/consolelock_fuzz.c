#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/consolelock/tests/kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void cl_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static consolelock_stat_rc cl_fuzz_stat_val;
static uint32_t cl_fuzz_uid_val;

static consolelock_stat_rc cl_fuzz_probe(void *ctx, const char *path, uint32_t *out_uid) {
    (void)ctx;
    (void)path;
    *out_uid = cl_fuzz_uid_val;
    return cl_fuzz_stat_val;
}

static const consolelock_stat_ops cl_fuzz_ops = {cl_fuzz_probe};

typedef struct cl_fuzz_model {
    uint32_t total;
    bool locked;
    uint8_t reason;
    bool reported;
} cl_fuzz_model;

static void cl_fuzz_step(cl_fuzz_model *model, uint64_t probe_num, consolelock_stat_rc stat_rc, uint32_t file_uid) {
    uint8_t want_reason = 0u;
    consolelock_probe req = {.probe_num = probe_num};
    cl_fuzz_stat_val = stat_rc;
    cl_fuzz_uid_val = file_uid;
    cl_fuzz_require(consolelock_kit_deliver_raw(&req, sizeof req, false));
    cl_fuzz_require(consolelock_kit_run());
    bool want_locked = consolelock_classify(stat_rc, file_uid, 1000u, &want_reason);
    uint32_t now_total = consolelock_kit_state()->total;
    bool changed = !model->reported || model->locked != want_locked || model->reason != want_reason;
    cl_fuzz_require(now_total == model->total + (changed ? 1u : 0u));
    cl_fuzz_require(consolelock_is_locked(&consolelock_kit.probe) == want_locked);
    model->total = now_total;
    model->locked = want_locked;
    model->reason = want_reason;
    model->reported = true;
}

static void cl_fuzz_drive_state(const uint8_t *data, size_t size) {
    consolelock_config cfg = {
        .host = &consolelock_kit.host,
        .stat_port = {&cl_fuzz_ops, NULL},
        .kinds = {CL_KIT_SYSTEM, CL_KIT_OUT_PROBE, CL_KIT_IN_LOCKED, CL_KIT_IN_UNLOCKED},
        .lock_path = core_str_from_cstr("lock"),
        .expected_uid = 1000u,
    };
    cl_fuzz_model model = {0u, true, 0u, false};
    consolelock_kit_reset(1000u, 1000u);
    cl_fuzz_require(consolelock_kit_start("lock"));
    cl_fuzz_require(consolelock_init(&consolelock_kit.probe, &cfg));
    for (size_t idx = 0u; idx + 2u <= size && idx < 32u; idx += 2u) {
        consolelock_stat_rc stat_rc = (consolelock_stat_rc)(data[idx] % 8u);
        uint32_t file_uid = (data[idx + 1u] & 1u) != 0u ? 1000u : 2000u;
        cl_fuzz_step(&model, idx + 1u, stat_rc, file_uid);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t expected_uid = 1000u;
    for (size_t idx = 0u; idx + 2u <= size; idx += 2u) {
        consolelock_stat_rc stat_rc = (consolelock_stat_rc)(data[idx] % 8u);
        uint32_t file_uid = (data[idx + 1u] & 1u) != 0u ? expected_uid : 2000u;
        uint8_t reason = 99u;
        bool locked = consolelock_classify(stat_rc, file_uid, expected_uid, &reason);
        if (stat_rc == CONSOLELOCK_STAT_MISSING) {
            cl_fuzz_require(!locked && reason == 0u);
        } else {
            cl_fuzz_require(locked && reason >= 1u && reason <= 6u);
        }
    }
    cl_fuzz_drive_state(data, size);
    return 0;
}
