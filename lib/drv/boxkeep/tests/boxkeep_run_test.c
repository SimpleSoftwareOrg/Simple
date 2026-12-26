#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

static attemptfile_end end;

static void expect_end(ctest_t *test, int32_t code) {
    memset(&end, 0, sizeof end);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, keepkit_live(0), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&end));
    CHECK_EQ_I64(test, end.code, code);
    CHECK_EQ_U64(test, end.cause, ATTEMPTFILE_CAUSE_EXIT);
    CHECK(test, memcmp(&end.key, &keepkit_key, sizeof end.key) == 0);
    CHECK(test, keepkit_digest_fits(&end));
    CHECK_EQ_U64(test, keepkit_now()->wrong_turns, 0);
    CHECK_EQ_U64(test, keepkit_closed_folders(), keepkit_now()->opened_folders);
    CHECK_EQ_U64(test, simproc_open_fds(&keepkit_now()->world), 0);
}

static void t_a_program_runs_and_its_end_is_written(ctest_t *test) {
    for (uint64_t seed = 0; seed < 4u; seed++) {
        const simproc_child *child;
        (void)keepkit_begin_world("/sim/talk", seed);
        expect_end(test, 7);
        CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\nlast\n")));
        CHECK(test, keepkit_holds("c1-e1-a7.err", core_str_from_cstr("warn\n")));
        CHECK_EQ_U64(test, end.cpu_ms, 1503);
        CHECK_EQ_U64(test, end.peak_kib, 4096);
        CHECK_EQ_U64(test, keepkit_starts(), 1);
        CHECK_EQ_STR(test, keepkit_now()->lock_path, "/keep/c1-e1-a7.hold");
        child = &keepkit_now()->world.children[0];
        CHECK_EQ_MEM(test, child->args, child->args_len, "/sim/talk\0/sim/talk", sizeof "/sim/talk\0/sim/talk");
        CHECK_EQ_MEM(test, child->env, child->env_len, "HOME=/work", sizeof "HOME=/work");
        CHECK_EQ_I64(test, child->cwd_fd, KEEPKIT_CWD_FD);
    }
}

static void t_the_start_is_on_disk_with_the_boot_number(ctest_t *test) {
    static uint8_t want[ATTEMPTFILE_STARTED_BYTES];
    const attemptfile_started started = {keepkit_key, KEEPKIT_BOOT};
    (void)keepkit_begin_world("/sim/talk", 0);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
    CHECK(test, attemptfile_started_write(want, &started));
    CHECK(test, keepkit_holds("c1-e1-a7.started", (core_str_t){(const char *)want, sizeof want}));
}

static void t_a_program_killed_by_a_signal_does_not_end_with_0(ctest_t *test) {
    (void)keepkit_begin_world("/sim/killed", 0);
    expect_end(test, 137);
    CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\n")));
}

static void t_a_program_that_cannot_be_started_ends_with_127(ctest_t *test) {
    const simproc_fault no_fork = {SIMPROC_CALL_FORK, 0, EAGAIN};
    (void)keepkit_begin_world("/sim/unknown", 0);
    expect_end(test, 127);
    CHECK_EQ_U64(test, keepkit_time(), KEEPKIT_START_MS);
    (void)keepkit_begin_world("/sim/broken", 0);
    expect_end(test, 127);
    (void)keepkit_begin_world("/sim/talk", 0);
    simproc_fault_arm(&keepkit_now()->world, &no_fork);
    expect_end(test, 127);
    (void)keepkit_begin_world("/sim/talk", 0);
    keepkit_order("/work/none", "/sim/talk");
    expect_end(test, 127);
    CHECK_EQ_U64(test, keepkit_starts(), 0);
}

static void t_a_left_over_child_holds_the_end_for_one_second(ctest_t *test) {
    (void)keepkit_begin_world("/sim/held", 0);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    simclock_advance(&keepkit_now()->clock, 130);
    while (keepkit_time() < KEEPKIT_START_MS + KEEPKIT_DRAIN_MS) {
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
        CHECK(test, !keepkit_there("c1-e1-a7.end"));
    }
    CHECK_EQ_U64(test, keepkit_time(), KEEPKIT_START_MS + KEEPKIT_DRAIN_MS);
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&end) && end.code == 3);
    CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\n")));
}

static void t_much_output_is_kept_whole(ctest_t *test) {
    for (uint64_t seed = 0; seed < 3u; seed++) {
        (void)keepkit_begin_world("/sim/flood", seed);
        expect_end(test, 0);
        CHECK(test, keepkit_holds("c1-e1-a7.out", keepkit_flood()));
    }
}

static void t_a_turn_without_a_run_is_a_wrong_call(ctest_t *test) {
    uint32_t wait_ms = 0;
    keepkit *kit = keepkit_begin_world("/sim/held", 0);
    CHECK_EQ_I64(test, boxkeep_turn(NULL, &wait_ms), BOXKEEP_WRONG_CALL);
    CHECK_EQ_I64(test, boxkeep_turn(&kit->keepers[0], &wait_ms), BOXKEEP_WRONG_CALL);
    expect_end(test, 3);
    CHECK_EQ_I64(test, boxkeep_turn(&kit->keepers[0], &wait_ms), BOXKEEP_WRONG_CALL);
    CHECK_EQ_I64(test, boxkeep_turn(&kit->keepers[0], NULL), BOXKEEP_WRONG_CALL);
}

CTEST_SUITE("boxkeep_run", {"a_program_runs_and_its_end_is_written", t_a_program_runs_and_its_end_is_written},
            {"the_start_is_on_disk_with_the_boot_number", t_the_start_is_on_disk_with_the_boot_number},
            {"a_program_killed_by_a_signal_does_not_end_with_0", t_a_program_killed_by_a_signal_does_not_end_with_0},
            {"a_program_that_cannot_be_started_ends_with_127", t_a_program_that_cannot_be_started_ends_with_127},
            {"a_left_over_child_holds_the_end_for_one_second", t_a_left_over_child_holds_the_end_for_one_second},
            {"much_output_is_kept_whole", t_much_output_is_kept_whole},
            {"a_turn_without_a_run_is_a_wrong_call", t_a_turn_without_a_run_is_a_wrong_call})
