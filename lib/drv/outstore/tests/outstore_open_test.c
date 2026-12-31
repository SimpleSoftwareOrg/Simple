#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_kit.h"

enum {
    LETTER_LEN = 40
};

static ports_kfs_err_t fault_remove_err;
static uint32_t fault_remove_calls;
static ports_kfs_ops_t fault_mem_ops;

static void settle_program_zero(void *context) {
    outstore_report report;
    const outstore_round round = {.now_s = (uint64_t)OUTSTORE_KIT_HOUR * OUTSTORE_HOUR_S, .ended = NULL, .ended_count = 0u};
    (void)context;
    (void)outstore_settle(outstore_kit_store(0), &round, &report);
}

static void die_memory_hook(void *context) {
    (void)context;
    (void)outstore_kit_fault(OUTBOOK_MEMORY, SIMFS_FAULT_DIE, 1u);
    (void)outstore_kit_write_name(OUTBOOK_MEMORY, "dead", (core_str_t){"x", 1u});
}

static const outstore_kit_hook_ops settle_program_zero_ops = {settle_program_zero};
static const outstore_kit_hook_ops die_memory_hook_ops = {die_memory_hook};

static ports_kfs_err_t fault_remove(void *context, core_str_t name) {
    (void)context;
    (void)name;
    fault_remove_calls++;
    return fault_remove_err;
}

static void t_a_damaged_output_is_missing_and_not_wrong(ctest_t *test) {
    char bad[LETTER_LEN];
    char good_b[LETTER_LEN];
    int32_t descriptor = -1;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const outindex_digest a_digest = outstore_kit_letter('a');
    const outindex_digest b_digest = outstore_kit_letter('b');
    memset(bad, 'x', sizeof bad);
    memset(good_b, 'b', sizeof good_b);
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bad, sizeof bad}));
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_MISSING);
    CHECK(test, !outstore_kit_has(OUTBOOK_MEMORY, &a_digest));
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &b_digest, (core_str_t){"", 0u}));
    CHECK(test, outstore_kit_write_raw(OUTBOOK_DISK, &b_digest, (core_str_t){good_b, sizeof good_b}));
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &b_digest, &descriptor), OUTSTORE_OK);
    CHECK_EQ_I64(test, descriptor, 101);
    CHECK(test, !outstore_kit_has(OUTBOOK_MEMORY, &b_digest));
    CHECK(test, outstore_kit_has(OUTBOOK_DISK, &b_digest));
    CHECK(test, outstore_kit_lock_free(0));
}

static void t_it_is_checked_once(ctest_t *test) {
    char bad[LETTER_LEN];
    int32_t descriptor = -1;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const outindex_digest a_digest = outstore_kit_letter('a');
    memset(bad, 'x', sizeof bad);
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_OK);
    CHECK_EQ_I64(test, descriptor, 100);
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bad, sizeof bad}));
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_OK);
    CHECK_EQ_I64(test, descriptor, 100);
    CHECK(test, outstore_kit_init_store(1, 1000u, 1000u));
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_MISSING);
    CHECK(test, !outstore_kit_has(OUTBOOK_MEMORY, &a_digest));
    CHECK(test, outstore_kit_lock_free(0));
}

static void t_nothing_is_lost_while_it_moves(ctest_t *test) {
    const outindex_digest a_digest = outstore_kit_letter('a');
    int32_t descriptor = -1;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_init_store(0, 80u, 100u));
    outstore_kit_hook_io(1, 1u, &settle_program_zero_ops, NULL);
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_OK);
    CHECK_EQ_I64(test, descriptor, 101);
    CHECK(test, outstore_kit_hooked());
    CHECK(test, outstore_kit_lock_free(0));
}

static void t_verify_io_error_is_failed(ctest_t *test) {
    char bad[LETTER_LEN];
    int32_t descriptor = -1;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const outindex_digest a_digest = outstore_kit_letter('a');
    memset(bad, 'x', sizeof bad);
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bad, sizeof bad}));
    outstore_kit_hook_lock(1, 1u, &die_memory_hook_ops, NULL);
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_FAILED);
    CHECK(test, outstore_kit_hooked());
    CHECK(test, simfs_revive(outstore_kit_disk(OUTBOOK_MEMORY)));
    CHECK(test, outstore_kit_has(OUTBOOK_MEMORY, &a_digest));
    CHECK(test, outstore_kit_lock_free(0));
}

static void t_remove_error_is_failed(ctest_t *test) {
    char bad[LETTER_LEN];
    int32_t descriptor = -1;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const outindex_digest a_digest = outstore_kit_letter('a');
    memset(bad, 'x', sizeof bad);
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bad, sizeof bad}));
    outstore *store = outstore_kit_store(1);
    fault_mem_ops = *store->config.folders[OUTBOOK_MEMORY].ops;
    fault_mem_ops.remove = fault_remove;
    store->config.folders[OUTBOOK_MEMORY].ops = &fault_mem_ops;
    fault_remove_calls = 0u;
    fault_remove_err = PORTS_KFS_E_IO;
    CHECK_EQ_I64(test, outstore_open(store, &a_digest, &descriptor), OUTSTORE_FAILED);
    CHECK_EQ_U64(test, fault_remove_calls, 1u);
    CHECK(test, outstore_kit_has(OUTBOOK_MEMORY, &a_digest));
    fault_remove_err = PORTS_KFS_E_NOT_FOUND;
    CHECK_EQ_I64(test, outstore_open(store, &a_digest, &descriptor), OUTSTORE_MISSING);
    CHECK_EQ_U64(test, fault_remove_calls, 2u);
    CHECK(test, outstore_kit_lock_free(0));
}

static void t_a_damaged_output_stays_while_the_lock_is_busy(ctest_t *test) {
    char bytes[LETTER_LEN];
    int32_t descriptor = -1;
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    outstore *store = outstore_kit_store(1);
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const outindex_digest a_digest = outstore_kit_letter('a');
    memset(bytes, 'x', sizeof bytes);
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bytes, sizeof bytes}));
    memset(bytes, 'a', sizeof bytes);
    CHECK_EQ_I64(test, outindex_hold(outstore_kit_index(0)), OUTINDEX_OK);
    CHECK_EQ_I64(test, outstore_open(store, &a_digest, &descriptor), OUTSTORE_MISSING);
    CHECK(test, outstore_kit_has(OUTBOOK_MEMORY, &a_digest));
    outindex_release(outstore_kit_index(0));
    CHECK_EQ_I64(test, outstore_put(store, (core_str_t){bytes, sizeof bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_open(store, &a_digest, &descriptor), OUTSTORE_MISSING);
    CHECK(test, !outstore_kit_has(OUTBOOK_MEMORY, &a_digest));
    CHECK_EQ_I64(test, outstore_put(store, (core_str_t){bytes, sizeof bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_open(store, &a_digest, &descriptor), OUTSTORE_OK);
    CHECK(test, outstore_kit_lock_free(0));
}

CTEST_SUITE("outstore_open",
            {"a_damaged_output_is_missing_and_not_wrong", t_a_damaged_output_is_missing_and_not_wrong},
            {"a_damaged_output_stays_while_the_lock_is_busy", t_a_damaged_output_stays_while_the_lock_is_busy},
            {"it_is_checked_once", t_it_is_checked_once},
            {"nothing_is_lost_while_it_moves", t_nothing_is_lost_while_it_moves},
            {"verify_io_error_is_failed", t_verify_io_error_is_failed},
            {"remove_error_is_failed", t_remove_error_is_failed})
