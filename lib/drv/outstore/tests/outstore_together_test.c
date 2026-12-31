#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_kit.h"

enum {
    LETTER_LEN = 40,
    STEP_LEN = 32
};

static const uint64_t start_s = (uint64_t)OUTSTORE_KIT_HOUR * OUTSTORE_HOUR_S;

static outindex_digest step_key(void) {
    char bytes[STEP_LEN];
    memset(bytes, 's', sizeof bytes);
    return outstore_kit_digest(bytes, sizeof bytes);
}

static bool seed_with_step(void) {
    const outindex_result step = {
        .key = step_key(),
        .digest = outstore_kit_letter('a'),
        .workspace = 7u,
        .edit = 1u,
        .hour = OUTSTORE_KIT_HOUR - 10u,
    };
    return outstore_kit_seed_abc() && outstore_note(outstore_kit_store(0), &step, 1u) == OUTSTORE_OK;
}

static void settle_two(void *context) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    (void)context;
    (void)outstore_settle(outstore_kit_store(1), &round, &report);
}

static void put_d_two(void *context) {
    char d_bytes[LETTER_LEN];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 8u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    (void)context;
    memset(d_bytes, 'd', sizeof d_bytes);
    (void)outstore_put(outstore_kit_store(1), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest);
}

static void open_and_put_a_two(void *context) {
    char a_bytes[LETTER_LEN];
    outindex_digest digest;
    int32_t descriptor = -1;
    const outstore_owner owner = {.workspace = 8u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = true};
    (void)context;
    memset(a_bytes, 'a', sizeof a_bytes);
    const outindex_digest a_digest = outstore_kit_letter('a');
    (void)outstore_open(outstore_kit_store(1), &a_digest, &descriptor);
    (void)outstore_put(outstore_kit_store(1), (core_str_t){a_bytes, sizeof a_bytes}, &owner, &digest);
}

static const outstore_kit_hook_ops settle_two_ops = {settle_two};
static const outstore_kit_hook_ops put_d_two_ops = {put_d_two};
static const outstore_kit_hook_ops open_and_put_a_two_ops = {open_and_put_a_two};

static bool has_step_row(void) {
    const outindex_digest key = step_key();
    outindex_result found;
    return outstore_kit_row_found(1, &key, &found);
}

static void t_two_programs_settle_at_once(ctest_t *test) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, seed_with_step());
    CHECK(test, outstore_kit_init_store(0, 100u, 100u));
    CHECK(test, outstore_kit_init_store(1, 100u, 100u));
    outstore_kit_hook_lock(0, 1u, &settle_two_ops, NULL);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_hooked());
    CHECK(test, outstore_kit_state_eq("bc", "a") && has_step_row());
    CHECK_EQ_U64(test, outstore_kit_row_count(1), 4u);
    CHECK(test, report.moved == 0u && report.lost == 1u);
    CHECK(test, outstore_kit_lock_free(1));
}

static bool moved_with_step(void) {
    return outstore_kit_state_eq("bc", "a") && has_step_row() && outstore_kit_row_count(1) == 4u;
}

static void t_one_drops_what_two_has_moved(ctest_t *test) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, seed_with_step());
    CHECK(test, outstore_kit_init_store(0, 80u, 30u) && outstore_kit_init_store(1, 80u, 100u));
    outstore_kit_hook_lock(0, 1u, &settle_two_ops, NULL);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_hooked() && moved_with_step() && report.dropped == 1u);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("bc", "") && outstore_kit_rows_eq(1, "bc"));
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_two_put_the_same(ctest_t *test) {
    char d_bytes[LETTER_LEN];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    outstore_kit_reset();
    memset(d_bytes, 'd', sizeof d_bytes);
    const uint64_t before = outstore_kit_steps(OUTBOOK_MEMORY);
    outstore_kit_hook_lock(0, 1u, &put_d_two_ops, NULL);
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK(test, outstore_kit_hooked());
    CHECK_EQ_U64(test, outstore_kit_steps(OUTBOOK_MEMORY) - before, 4u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_good_one_is_not_removed(ctest_t *test) {
    char bad[LETTER_LEN];
    int32_t descriptor = -1;
    const outindex_digest a_digest = outstore_kit_letter('a');
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    memset(bad, 'x', sizeof bad);
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bad, sizeof bad}));
    outstore_kit_hook_lock(0, 1u, &open_and_put_a_two_ops, NULL);
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(0), &a_digest, &descriptor), OUTSTORE_OK);
    CHECK(test, outstore_kit_hooked());
    CHECK(test, outstore_kit_has(OUTBOOK_MEMORY, &a_digest));
    CHECK(test, outstore_kit_lock_free(1));
}

CTEST_SUITE("outstore_together",
            {"two_programs_settle_at_once", t_two_programs_settle_at_once},
            {"one_drops_what_two_has_moved", t_one_drops_what_two_has_moved},
            {"two_put_the_same", t_two_put_the_same},
            {"a_good_one_is_not_removed", t_a_good_one_is_not_removed})
