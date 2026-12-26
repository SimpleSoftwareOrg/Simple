#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_kit.h"

enum {
    LETTER_LEN = 40
};

static const uint64_t start_s = (uint64_t)OUTSTORE_KIT_HOUR * OUTSTORE_HOUR_S;

static bool abc_open_right(void) {
    const char letters[] = "abc";
    int32_t descriptor = -1;
    for (size_t spot = 0; spot < 3u; spot++) {
        const outindex_digest digest = outstore_kit_letter(letters[spot]);
        if (outstore_open(outstore_kit_store(1), &digest, &descriptor) != OUTSTORE_OK) return false;
    }
    return true;
}

static void check_move_steps(ctest_t *test, uint32_t folder, uint64_t count) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    for (uint64_t step = 1u; step <= count; step++) {
        outstore_kit_reset();
        CHECK(test, outstore_kit_seed_abc());
        CHECK(test, outstore_kit_init_store(0, 80u, 100u));
        CHECK(test, outstore_kit_fault(folder, SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_FAILED);
        outstore_kit_revive(0);
        CHECK(test, outstore_kit_init_store(1, 80u, 100u));
        CHECK(test, abc_open_right());
        CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(1), &round, &report), OUTSTORE_OK);
        CHECK(test, outstore_kit_state_eq("bc", "a") && outstore_kit_rows_eq(0, "abc"));
        CHECK(test, outstore_kit_lock_free(0));
    }
}

static void check_drop_steps(ctest_t *test, uint32_t folder, uint64_t count) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    for (uint64_t step = 1u; step <= count; step++) {
        outstore_kit_reset();
        CHECK(test, outstore_kit_seed_abc());
        CHECK(test, outstore_kit_init_store(0, 80u, 30u));
        CHECK(test, outstore_kit_fault(folder, SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_FAILED);
        outstore_kit_revive(0);
        CHECK(test, outstore_kit_init_store(1, 80u, 30u));
        CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(1), &round, &report), OUTSTORE_OK);
        CHECK(test, outstore_kit_state_eq("bc", "") && outstore_kit_rows_eq(0, "bc"));
        CHECK(test, outstore_kit_lock_free(0));
    }
}

static void check_put_steps(ctest_t *test) {
    char d_bytes[LETTER_LEN];
    outindex_digest digest;
    const outindex_digest d_digest = outstore_kit_letter('d');
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    memset(d_bytes, 'd', sizeof d_bytes);
    for (uint64_t step = 1u; step <= 4u; step++) {
        int32_t descriptor = -1;
        outstore_kit_reset();
        CHECK(test, outstore_kit_seed_abc());
        CHECK(test, outstore_kit_fault(OUTBOOK_MEMORY, SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest), OUTSTORE_FAILED);
        outstore_kit_revive(0);
        const outstore_rc expected = step < 4u ? OUTSTORE_MISSING : OUTSTORE_OK;
        CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &d_digest, &descriptor), expected);
        CHECK(test, outstore_kit_lock_free(0));
    }
}

static void check_exact_move_order(ctest_t *test) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    const char *want_mem[] = {"abc", "abc", "abc", "abc", "abc", "bc"};
    const char *want_disk[] = {"", "", "", "a", "a", "a"};
    for (uint64_t step = 1u; step <= 6u; step++) {
        const uint32_t folder = step <= 4u ? OUTBOOK_DISK : OUTBOOK_MEMORY;
        const uint64_t stop = step <= 4u ? step : step - 4u;
        outstore_kit_reset();
        CHECK(test, outstore_kit_seed_abc());
        CHECK(test, outstore_kit_init_store(0, 80u, 100u));
        CHECK(test, outstore_kit_fault(folder, SIMFS_FAULT_DIE, stop));
        CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_FAILED);
        outstore_kit_revive(0);
        CHECK(test, outstore_kit_state_eq(want_mem[step - 1u], want_disk[step - 1u]));
    }
}

static void measure_settle(ctest_t *test, uint64_t disk_limit, uint64_t out_steps[OUTSTORE_KIT_FOLDERS]) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const uint64_t base[3] = {outstore_kit_steps(0), outstore_kit_steps(1), outstore_kit_steps(2)};
    CHECK(test, outstore_kit_init_store(0, 80u, disk_limit));
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    for (uint32_t folder = 0; folder < OUTSTORE_KIT_FOLDERS; folder++) out_steps[folder] = outstore_kit_steps(folder) - base[folder];
}

static void t_a_stop_at_every_file_step(ctest_t *test) {
    uint64_t move_steps[OUTSTORE_KIT_FOLDERS];
    uint64_t drop_steps[OUTSTORE_KIT_FOLDERS];
    measure_settle(test, 100u, move_steps);
    CHECK(test, move_steps[OUTBOOK_DISK] == 4u && move_steps[OUTBOOK_MEMORY] == 2u);
    for (uint32_t folder = 0; folder < OUTSTORE_KIT_FOLDERS; folder++) check_move_steps(test, folder, move_steps[folder]);
    measure_settle(test, 30u, drop_steps);
    for (uint32_t folder = 0; folder < OUTSTORE_KIT_FOLDERS; folder++) check_drop_steps(test, folder, drop_steps[folder]);
    check_exact_move_order(test);
    check_put_steps(test);
}

CTEST_SUITE("outstore_stop", {"a_stop_at_every_file_step", t_a_stop_at_every_file_step})
