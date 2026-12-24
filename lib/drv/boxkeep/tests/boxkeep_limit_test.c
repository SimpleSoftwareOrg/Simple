#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

enum { ODD_WALL_MS = 1730, ODD_MS = 130, LATE_WALL_MS = 3800, NO_STOP_MS = 100000, BIG = KEEPKIT_DISK_BYTES, HANGING_START_MS = 30 };

typedef struct scene {
    const char *program;
    uint64_t limits[BOXOUT_STREAMS];
    uint64_t wall_ms;
    uint64_t stop_ms;
    attemptfile_cause cause;
    int32_t code;
} scene;

static attemptfile_end end;
static uint64_t term_ms;

static void begin(ctest_t *test, const char *program, uint64_t wall_ms) {
    (void)keepkit_begin_world(program, 0);
    keepkit_wall(wall_ms);
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
}

static void live_for(ctest_t *test, uint64_t time_ms) {
    while (keepkit_time() < KEEPKIT_START_MS + time_ms) {
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    }
}

static void expect_end(ctest_t *test, attemptfile_cause cause, int32_t code) {
    memset(&end, 0, sizeof end);
    CHECK_EQ_I64(test, keepkit_live(0), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&end) && keepkit_digest_fits(&end));
    CHECK_EQ_U64(test, end.cause, cause);
    CHECK_EQ_I64(test, end.code, code);
    CHECK_EQ_U64(test, keepkit_starts(), 1);
    CHECK_EQ_U64(test, keepkit_now()->wrong_turns, 0);
}

static uint64_t death_ms(void) {
    return keepkit_now()->world.children[0].ended_ms;
}

static void t_the_wall_limit_ends_a_program_that_ignores_term(ctest_t *test) {
    begin(test, "/sim/deaf", ODD_WALL_MS);
    live_for(test, ODD_WALL_MS - KEEPKIT_TURN_MS);
    simclock_advance(&keepkit_now()->clock, KEEPKIT_START_MS + ODD_WALL_MS - 1u - keepkit_time());
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 0);
    CHECK_EQ_U64(test, keepkit_time(), KEEPKIT_START_MS + ODD_WALL_MS);
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 1);
    CHECK_EQ_U64(test, term_ms, KEEPKIT_START_MS + ODD_WALL_MS);
    simclock_advance(&keepkit_now()->clock, KEEPKIT_TERM_MS - KEEPKIT_TURN_MS - 1u);
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 1);
    expect_end(test, ATTEMPTFILE_CAUSE_WALL, 137);
    CHECK_EQ_U64(test, death_ms(), term_ms + KEEPKIT_TERM_MS);
}

static void t_the_longest_wall_limit_is_not_over_at_once(ctest_t *test) {
    begin(test, "/sim/talk", UINT64_MAX);
    expect_end(test, ATTEMPTFILE_CAUSE_EXIT, 7);
}

static void t_a_stop_ends_the_program_once(ctest_t *test) {
    begin(test, "/sim/hangs", KEEPKIT_WALL_MS);
    live_for(test, 700);
    keepkit_stop();
    expect_end(test, ATTEMPTFILE_CAUSE_STOPPED, 143);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 2);
    CHECK_EQ_I64(test, keepkit_start(1), BOXKEEP_HAS_END);
    begin(test, "/sim/deaf", KEEPKIT_WALL_MS);
    keepkit_stop();
    live_for(test, 1000);
    keepkit_remove("c1-e1-a7.stop");
    live_for(test, 2000);
    keepkit_stop();
    expect_end(test, ATTEMPTFILE_CAUSE_STOPPED, 137);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 3);
    CHECK_EQ_U64(test, term_ms, KEEPKIT_START_MS);
    CHECK_EQ_U64(test, death_ms(), KEEPKIT_START_MS + KEEPKIT_TERM_MS);
}

static uint32_t turn_after(ctest_t *test, uint64_t time_ms) {
    uint32_t wait_ms = 0;
    simclock_advance(&keepkit_now()->clock, time_ms);
    CHECK_EQ_I64(test, boxkeep_turn(&keepkit_now()->keepers[0], &wait_ms), BOXKEEP_RUNS);
    return wait_ms;
}

static void t_a_stop_is_looked_for_twice_a_second(ctest_t *test) {
    begin(test, "/sim/hangs", KEEPKIT_WALL_MS);
    CHECK_EQ_U64(test, turn_after(test, 0), KEEPKIT_LOOK_MS);
    keepkit_stop();
    CHECK_EQ_U64(test, turn_after(test, ODD_MS), KEEPKIT_LOOK_MS - ODD_MS);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 0);
    CHECK_EQ_U64(test, turn_after(test, KEEPKIT_LOOK_MS - ODD_MS), KEEPKIT_TURN_MS);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 1);
}

static void play(ctest_t *test, const scene *now) {
    keepkit *kit = keepkit_begin_world(now->program, 0);
    boxkeep_config config = keepkit_config(0);
    keepkit_wall(now->wall_ms);
    memcpy(config.limits, now->limits, sizeof config.limits);
    CHECK_EQ_I64(test, boxkeep_begin(&kit->keepers[0], &config, &keepkit_key), BOXKEEP_RUNS);
    if (now->stop_ms != NO_STOP_MS) {
        live_for(test, now->stop_ms);
        keepkit_stop();
    }
    expect_end(test, now->cause, now->code);
}

static void t_the_first_reason_stays_the_cause(ctest_t *test) {
    static const scene scenes[] = {
        {"/sim/slow", {BIG, BIG}, 500, 2000, ATTEMPTFILE_CAUSE_WALL, 5},
        {"/sim/slow", {BIG, BIG}, 2000, 500, ATTEMPTFILE_CAUSE_STOPPED, 5},
        {"/sim/slow", {8, BIG}, 500, NO_STOP_MS, ATTEMPTFILE_CAUSE_WALL, 5},
        {"/sim/slow", {8, BIG}, 2000, NO_STOP_MS, ATTEMPTFILE_CAUSE_DISK, 5},
        {"/sim/slow", {8, BIG}, BIG, 500, ATTEMPTFILE_CAUSE_STOPPED, 5},
        {"/sim/slow", {8, BIG}, BIG, 2000, ATTEMPTFILE_CAUSE_DISK, 5},
        {"/sim/slow", {BIG, BIG}, 500, NO_STOP_MS, ATTEMPTFILE_CAUSE_WALL, 5},
        {"/sim/slow", {BIG, BIG}, BIG, 500, ATTEMPTFILE_CAUSE_STOPPED, 5},
        {"/sim/slow", {8, BIG}, BIG, NO_STOP_MS, ATTEMPTFILE_CAUSE_DISK, 5},
        {"/sim/held", {BIG, BIG}, 500, NO_STOP_MS, ATTEMPTFILE_CAUSE_EXIT, 3},
        {"/sim/held", {BIG, BIG}, BIG, 500, ATTEMPTFILE_CAUSE_EXIT, 3},
        {"/sim/held", {3, BIG}, BIG, NO_STOP_MS, ATTEMPTFILE_CAUSE_EXIT, 3},
        {"/sim/slow", {8, BIG}, 1000, 1000, ATTEMPTFILE_CAUSE_WALL, 5},
        {"/sim/slow", {8, BIG}, BIG, 1000, ATTEMPTFILE_CAUSE_STOPPED, 5},
    };
    for (size_t place = 0; place < sizeof scenes / sizeof scenes[0]; place++) {
        play(test, &scenes[place]);
    }
}

static void t_too_much_output_ends_the_box_with_disk(ctest_t *test) {
    static const scene output = {"/sim/talk", {8, BIG}, BIG, NO_STOP_MS, ATTEMPTFILE_CAUSE_DISK, 7};
    static const scene errors = {"/sim/talk", {BIG, 3}, BIG, NO_STOP_MS, ATTEMPTFILE_CAUSE_DISK, 7};
    static const scene exact = {"/sim/talk", {11, 5}, BIG, NO_STOP_MS, ATTEMPTFILE_CAUSE_EXIT, 7};
    play(test, &output);
    CHECK(test, keepkit_signals(&term_ms) > 0u);
    CHECK_EQ_U64(test, term_ms, KEEPKIT_START_MS + 3000);
    CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\nla")));
    CHECK(test, keepkit_holds("c1-e1-a7.err", core_str_from_cstr("warn\n")));
    play(test, &errors);
    CHECK(test, keepkit_signals(&term_ms) > 0u);
    CHECK_EQ_U64(test, term_ms, KEEPKIT_START_MS + KEEPKIT_TURN_MS);
    CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\nlast\n")));
    CHECK(test, keepkit_holds("c1-e1-a7.err", core_str_from_cstr("war")));
    play(test, &exact);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 1);
    CHECK_EQ_U64(test, term_ms, KEEPKIT_START_MS + KEEPKIT_LAST_MS);
}

static int64_t read_nothing(void *ctx, int32_t descriptor, void *buffer, size_t capacity) {
    (void)ctx;
    (void)descriptor;
    (void)buffer;
    (void)capacity;
    return -EAGAIN;
}

static void t_a_start_that_hangs_has_its_limits(ctest_t *test) {
    keepkit *kit = keepkit_begin_world("/sim/hangs", 0);
    boxkeep_config config = keepkit_config(0);
    pproc_sys_t hanging = *config.sys;
    hanging.read = read_nothing;
    config.sys = &hanging;
    keepkit_wall(HANGING_START_MS);
    CHECK_EQ_I64(test, boxkeep_begin(&kit->keepers[0], &config, &keepkit_key), BOXKEEP_RUNS);
    live_for(test, HANGING_START_MS + 1u);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 1);
    CHECK_EQ_U64(test, term_ms, KEEPKIT_START_MS + HANGING_START_MS);
    hanging.read = simproc_table()->read;
    expect_end(test, ATTEMPTFILE_CAUSE_WALL, 143);
}

static void t_a_signal_that_failed_is_sent_again(ctest_t *test) {
    const simproc_fault no_kill = {SIMPROC_CALL_KILL, 0, EPERM};
    begin(test, "/sim/hangs", KEEPKIT_TURN_MS);
    simproc_fault_arm(&keepkit_now()->world, &no_kill);
    expect_end(test, ATTEMPTFILE_CAUSE_WALL, 143);
    CHECK_EQ_U64(test, keepkit_signals(&term_ms), 3);
    begin(test, "/sim/slow", LATE_WALL_MS);
    simproc_fault_arm(&keepkit_now()->world, &no_kill);
    expect_end(test, ATTEMPTFILE_CAUSE_EXIT, 5);
}

CTEST_SUITE("boxkeep_limit", {"the_wall_limit_ends_a_program_that_ignores_term", t_the_wall_limit_ends_a_program_that_ignores_term},
            {"the_longest_wall_limit_is_not_over_at_once", t_the_longest_wall_limit_is_not_over_at_once},
            {"a_stop_ends_the_program_once", t_a_stop_ends_the_program_once},
            {"a_stop_is_looked_for_twice_a_second", t_a_stop_is_looked_for_twice_a_second},
            {"the_first_reason_stays_the_cause", t_the_first_reason_stays_the_cause},
            {"too_much_output_ends_the_box_with_disk", t_too_much_output_ends_the_box_with_disk},
            {"a_start_that_hangs_has_its_limits", t_a_start_that_hangs_has_its_limits},
            {"a_signal_that_failed_is_sent_again", t_a_signal_that_failed_is_sent_again})
