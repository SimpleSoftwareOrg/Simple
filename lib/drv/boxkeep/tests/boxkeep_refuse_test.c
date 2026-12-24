#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

static attemptfile_closed closed;

static void put_closed(uint64_t first, uint64_t last) {
    static uint8_t bytes[ATTEMPTFILE_CLOSED_BYTES];
    memset(&closed, 0, sizeof closed);
    for (uint64_t seq = first; seq <= last; seq++) {
        attemptfile_key key = {seq, keepkit_key.cluster, keepkit_key.epoch};
        (void)attemptfile_close(&closed, &key);
    }
    (void)attemptfile_closed_write(bytes, &closed);
    keepkit_put("closed", bytes, sizeof bytes);
}

static void expect_refused(ctest_t *test, boxkeep_rc code) {
    keepkit *kit = keepkit_now();
    uint64_t steps = simfs_steps(&kit->disk);
    uint32_t wait_ms = 0;
    CHECK_EQ_I64(test, keepkit_start(0), code);
    CHECK_EQ_U64(test, keepkit_starts(), 0);
    CHECK_EQ_U64(test, simfs_steps(&kit->disk), steps);
    CHECK_EQ_I64(test, kit->holder, -1);
    CHECK_EQ_I64(test, boxkeep_turn(&kit->keepers[0], &wait_ms), BOXKEEP_WRONG_CALL);
}

static boxkeep_rc inside;

static ports_lock_err_t acquire_and_begin_again(void *ctx, core_str_t path, uint64_t deadline_ms) {
    boxkeep_config config = keepkit_config(0);
    ports_lock_err_t result = config.lock.ops->acquire(ctx, path, deadline_ms);
    inside = keepkit_start(1);
    return result;
}

static void t_a_second_keeper_starts_nothing(ctest_t *test) {
    keepkit *kit = keepkit_begin_world("/sim/talk", 0);
    boxkeep_config config = keepkit_config(0);
    ports_lock_ops_t between = *config.lock.ops;
    between.acquire = acquire_and_begin_again;
    config.lock.ops = &between;
    CHECK_EQ_I64(test, boxkeep_begin(&kit->keepers[0], &config, &keepkit_key), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, inside, BOXKEEP_LOCK_BUSY);
    CHECK_EQ_U64(test, keepkit_time(), KEEPKIT_START_MS + KEEPKIT_LOCK_WAIT_MS);
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, keepkit_start(1), BOXKEEP_LOCK_BUSY);
    CHECK_EQ_U64(test, keepkit_starts(), 1);
    CHECK_EQ_I64(test, keepkit_live(0), BOXKEEP_ENDED);
    CHECK_EQ_I64(test, keepkit_start(1), BOXKEEP_HAS_END);
    CHECK_EQ_U64(test, keepkit_starts(), 1);
    CHECK_EQ_I64(test, kit->holder, -1);
}

static void t_a_closed_key_starts_nothing(ctest_t *test) {
    (void)keepkit_begin_world("/sim/talk", 0);
    put_closed(keepkit_key.seq, keepkit_key.seq);
    expect_refused(test, BOXKEEP_KEY_CLOSED);
    put_closed(keepkit_key.seq + 1u, keepkit_key.seq + ATTEMPTFILE_CLOSED_KEYS + 1u);
    CHECK_EQ_U64(test, closed.floor.seq, keepkit_key.seq + 1u);
    expect_refused(test, BOXKEEP_KEY_CLOSED);
    put_closed(keepkit_key.seq + 1u, keepkit_key.seq + 1u);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
}

static void t_another_order_than_the_spec_says_starts_nothing(ctest_t *test) {
    static const char other[] = "boxorder 1\ncwd /work/box\narg /sim/talk\nend\n";
    (void)keepkit_begin_world("/sim/talk", 0);
    keepkit_put("c1-e1-a7.order", other, sizeof other - 1u);
    expect_refused(test, BOXKEEP_OTHER_ORDER);
}

static void put_spec(const attemptfile_key *key, const char *text) {
    attemptfile_spec spec = {.key = *key};
    uint8_t bytes[ATTEMPTFILE_SPEC_BYTES];
    (void)sha256_of(text, strlen(text), spec.spec_digest);
    (void)attemptfile_spec_write(bytes, &spec);
    keepkit_put("c1-e1-a7.spec", bytes, sizeof bytes);
    keepkit_put("c1-e1-a7.order", text, strlen(text));
}

static void t_every_refusal_has_its_code(ctest_t *test) {
    static const char order[] = "boxorder 1\ncwd /work/box\narg /sim/talk\nend\n";
    static const struct {
        const char *name;
        boxkeep_rc code;
    } files[] = {{"c1-e1-a7.end", BOXKEEP_HAS_END}, {"c1-e1-a7.started", BOXKEEP_HAS_STARTED}, {"c1-e1-a7.stop", BOXKEEP_HAS_STOP},
                 {"closed", BOXKEEP_UNREADABLE}, {"c1-e1-a7.spec", BOXKEEP_NO_SPEC}};
    const attemptfile_key other = {8, 1, 1};
    for (size_t place = 0; place < sizeof files / sizeof files[0]; place++) {
        (void)keepkit_begin_world("/sim/talk", 0);
        keepkit_put(files[place].name, "x", place % 2u);
        expect_refused(test, files[place].code);
    }
    (void)keepkit_begin_world("/sim/talk", 0);
    put_spec(&other, order);
    expect_refused(test, BOXKEEP_NO_SPEC);
    put_spec(&keepkit_key, order + 1);
    expect_refused(test, BOXKEEP_BAD_ORDER);
    put_spec(&keepkit_key, order);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
}

static void t_a_missing_file_is_refused(ctest_t *test) {
    (void)keepkit_begin_world("/sim/talk", 0);
    keepkit_remove("c1-e1-a7.order");
    expect_refused(test, BOXKEEP_OTHER_ORDER);
    keepkit_remove("c1-e1-a7.spec");
    expect_refused(test, BOXKEEP_NO_SPEC);
}

static void t_a_disk_that_cannot_be_read_starts_nothing(ctest_t *test) {
    (void)keepkit_begin_world("/sim/talk", 0);
    CHECK(test, keepkit_fault(SIMFS_FAULT_DIE, 1));
    keepkit_put("other", "x", 1);
    expect_refused(test, BOXKEEP_UNREADABLE);
}

static void t_a_start_that_cannot_be_written_runs_nothing(ctest_t *test) {
    (void)keepkit_begin_world("/sim/talk", 0);
    CHECK(test, keepkit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_NOT_WRITTEN);
    CHECK_EQ_U64(test, keepkit_starts(), 0);
    CHECK_EQ_I64(test, keepkit_now()->holder, -1);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
}

static ports_lock_err_t broken_lock(void *ctx, core_str_t path, uint64_t deadline_ms) {
    (void)ctx;
    (void)path;
    (void)deadline_ms;
    return PORTS_LOCK_E_ERROR;
}

static void t_a_wrong_call_or_a_broken_lock_starts_nothing(ctest_t *test) {
    static const ports_lock_ops_t broken = {.acquire = broken_lock};
    const attemptfile_key none = {0, 1, 1};
    keepkit *kit = keepkit_begin_world("/sim/talk", 0);
    boxkeep_config config = keepkit_config(0);
    CHECK_EQ_I64(test, boxkeep_begin(NULL, &config, &keepkit_key), BOXKEEP_WRONG_CALL);
    CHECK_EQ_I64(test, boxkeep_begin(&kit->keepers[0], NULL, &keepkit_key), BOXKEEP_WRONG_CALL);
    CHECK_EQ_I64(test, boxkeep_begin(&kit->keepers[0], &config, &none), BOXKEEP_WRONG_CALL);
    config.sys = NULL;
    CHECK_EQ_I64(test, boxkeep_begin(&kit->keepers[0], &config, &keepkit_key), BOXKEEP_WRONG_CALL);
    config = keepkit_config(0);
    config.lock.ops = &broken;
    CHECK_EQ_I64(test, boxkeep_begin(&kit->keepers[0], &config, &keepkit_key), BOXKEEP_LOCK_FAILED);
    CHECK_EQ_U64(test, keepkit_starts(), 0);
}

CTEST_SUITE("boxkeep_refuse", {"a_second_keeper_starts_nothing", t_a_second_keeper_starts_nothing},
            {"a_closed_key_starts_nothing", t_a_closed_key_starts_nothing},
            {"another_order_than_the_spec_says_starts_nothing", t_another_order_than_the_spec_says_starts_nothing},
            {"every_refusal_has_its_code", t_every_refusal_has_its_code}, {"a_missing_file_is_refused", t_a_missing_file_is_refused},
            {"a_disk_that_cannot_be_read_starts_nothing", t_a_disk_that_cannot_be_read_starts_nothing},
            {"a_start_that_cannot_be_written_runs_nothing", t_a_start_that_cannot_be_written_runs_nothing},
            {"a_wrong_call_or_a_broken_lock_starts_nothing", t_a_wrong_call_or_a_broken_lock_starts_nothing})
