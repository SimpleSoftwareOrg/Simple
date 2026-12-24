#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

enum { LONG_MS = 60000, OUTPUT_BYTES = 16, ODD_MS = 130 };

static attemptfile_end end;

static void begin(ctest_t *test, const char *program) {
    (void)keepkit_begin_world(program, 0);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
}

static void live_until(ctest_t *test, uint64_t time_ms) {
    while (keepkit_time() < time_ms) {
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    }
}

static void expect_whole(ctest_t *test, int32_t code, core_str_t output) {
    CHECK_EQ_I64(test, keepkit_live(0), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&end) && end.code == code);
    CHECK(test, keepkit_digest_fits(&end));
    CHECK(test, keepkit_holds("c1-e1-a7.out", output));
    CHECK_EQ_U64(test, keepkit_starts(), 1);
    CHECK_EQ_U64(test, keepkit_now()->wrong_turns, 0);
}

static void t_a_full_disk_delays_the_end_and_does_not_lose_it(ctest_t *test) {
    static const struct {
        const char *program;
        size_t bytes;
        int32_t code;
    } cases[] = {{"/sim/flood", KEEPKIT_FLOOD_BYTES, 0}, {"/sim/brim", KEEPKIT_BRIM_BYTES, 4}};
    begin(test, "/sim/talk");
    live_until(test, KEEPKIT_START_MS + 2900);
    CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\n")));
    CHECK(test, keepkit_fault(SIMFS_FAULT_NO_SPACE, keepkit_used()));
    live_until(test, LONG_MS);
    CHECK(test, !keepkit_there("c1-e1-a7.end"));
    CHECK(test, keepkit_fault(SIMFS_FAULT_NONE, 0));
    expect_whole(test, 7, core_str_from_cstr("first\nlast\n"));
    for (size_t place = 0; place < sizeof cases / sizeof cases[0]; place++) {
        begin(test, cases[place].program);
        CHECK(test, keepkit_fault(SIMFS_FAULT_NO_SPACE, keepkit_used()));
        live_until(test, LONG_MS);
        CHECK(test, !keepkit_there("c1-e1-a7.end"));
        CHECK(test, keepkit_fault(SIMFS_FAULT_NONE, 0));
        expect_whole(test, cases[place].code, (core_str_t){keepkit_flood().ptr, cases[place].bytes});
    }
}

static void t_a_new_try_comes_after_exactly_five_seconds(ctest_t *test) {
    uint64_t failed_ms = KEEPKIT_START_MS + KEEPKIT_LAST_MS;
    begin(test, "/sim/talk");
    CHECK(test, keepkit_fault(SIMFS_FAULT_NO_SPACE, keepkit_used() + OUTPUT_BYTES));
    live_until(test, failed_ms + 1u);
    CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\nlast\n")));
    CHECK(test, keepkit_fault(SIMFS_FAULT_NONE, 0));
    simclock_advance(&keepkit_now()->clock, ODD_MS);
    live_until(test, failed_ms + KEEPKIT_RETRY_MS);
    CHECK_EQ_U64(test, keepkit_time(), failed_ms + KEEPKIT_RETRY_MS);
    CHECK(test, !keepkit_there("c1-e1-a7.end"));
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&end) && end.code == 7 && keepkit_digest_fits(&end));
}

static void t_a_keeper_without_its_files_ends(ctest_t *test) {
    keepkit *kit = keepkit_now();
    uint64_t steps;
    begin(test, "/sim/talk");
    CHECK(test, keepkit_fault(SIMFS_FAULT_NO_SPACE, keepkit_used()));
    live_until(test, KEEPKIT_START_MS + 2900);
    CHECK_EQ_I64(test, kit->world.children[0].state, SIMPROC_RUNNING);
    keepkit_remove("c1-e1-a7.started");
    CHECK(test, keepkit_fault(SIMFS_FAULT_NONE, 0));
    steps = simfs_steps(&kit->disk);
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_GONE);
    CHECK_EQ_U64(test, simfs_steps(&kit->disk), steps);
    CHECK(test, kit->world.children[0].state != SIMPROC_RUNNING);
    CHECK_EQ_U64(test, kit->wrong_turns, 0);
}

static void t_a_read_error_alone_does_not_end_a_keeper(ctest_t *test) {
    keepkit *kit = keepkit_now();
    begin(test, "/sim/talk");
    CHECK(test, keepkit_fault(SIMFS_FAULT_DIE, 1));
    live_until(test, LONG_MS);
    CHECK(test, keepkit_dead());
    CHECK(test, simfs_revive(&kit->disk));
    CHECK(test, !keepkit_there("c1-e1-a7.end"));
    expect_whole(test, 7, core_str_from_cstr("first\nlast\n"));
}

CTEST_SUITE("boxkeep_disk", {"a_full_disk_delays_the_end_and_does_not_lose_it", t_a_full_disk_delays_the_end_and_does_not_lose_it},
            {"a_new_try_comes_after_exactly_five_seconds", t_a_new_try_comes_after_exactly_five_seconds},
            {"a_keeper_without_its_files_ends", t_a_keeper_without_its_files_ends},
            {"a_read_error_alone_does_not_end_a_keeper", t_a_read_error_alone_does_not_end_a_keeper})
