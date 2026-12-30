#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

enum { FIRST_DEATHS = 16, SECOND_DEATHS = 16 };

typedef struct life {
    uint64_t steps;
    uint32_t starts;
    uint32_t cause;
    bool ended;
} life;

typedef struct scene {
    const char *program;
    uint64_t wall_ms;
    uint32_t cause;
    bool clears;
} scene;

static const scene scenes[] = {{"/sim/talk", KEEPKIT_WALL_MS, ATTEMPTFILE_CAUSE_EXIT, true},
                               {"/sim/deaf", 1000, ATTEMPTFILE_CAUSE_WALL, false},
                               {"/sim/deaf", KEEPKIT_WALL_MS, ATTEMPTFILE_CAUSE_STOPPED, true}};

static void die(bool machine, bool started_is_lost) {
    keepkit *kit = keepkit_now();
    (void)simfs_revive(&kit->disk);
    if (started_is_lost) {
        keepkit_remove("c1-e1-a7.started");
    }
    simproc_parent_died(&kit->world);
    kit->holder = -1;
    kit->boot += machine ? 1u : 0u;
}

static void run(const scene *now, int32_t who) {
    boxkeep_rc result = keepkit_start(who);
    if (result == BOXKEEP_HAS_STARTED) {
        result = keepkit_settle(who);
    }
    if (result != BOXKEEP_RUNS) {
        return;
    }
    if (now->cause == ATTEMPTFILE_CAUSE_STOPPED) {
        keepkit_stop();
    }
    (void)keepkit_live(who);
}

static life live_twice(const scene *now, uint64_t step, bool machine, bool started_is_lost) {
    keepkit *kit = keepkit_begin_world(now->program, 0);
    attemptfile_end first = {0};
    attemptfile_end second = {0};
    uint64_t before;
    bool ended;
    if (now->clears) {
        keepkit_clear("/sim/clear");
    }
    keepkit_wall(now->wall_ms);
    before = simfs_steps(&kit->disk);
    (void)keepkit_fault(SIMFS_FAULT_DIE, step);
    run(now, 0);
    die(machine, started_is_lost);
    ended = keepkit_end(&first);
    run(now, 1);
    (void)keepkit_end(&second);
    return (life){simfs_steps(&kit->disk) - before, keepkit_starts(), second.cause, ended && memcmp(&first, &second, sizeof first) == 0};
}

static uint32_t most_starts(ctest_t *test, const scene *now, bool started_is_lost) {
    uint32_t most = 0;
    life whole = live_twice(now, UINT64_MAX, false, false);
    CHECK(test, whole.ended && whole.steps >= 11u);
    CHECK_EQ_U64(test, whole.cause, now->cause);
    for (uint64_t step = 1; step <= whole.steps; step++) {
        for (uint32_t machine = 0; machine < 2u; machine++) {
            uint32_t starts = live_twice(now, step, machine == 1u, started_is_lost).starts;
            most = starts > most ? starts : most;
        }
    }
    return most;
}

static void t_a_death_at_every_file_step_starts_at_most_once(ctest_t *test) {
    for (size_t place = 0; place < sizeof scenes / sizeof scenes[0]; place++) {
        CHECK_EQ_U64(test, most_starts(test, &scenes[place], false), 1);
    }
}

static void t_the_check_sees_a_second_start(ctest_t *test) {
    for (size_t place = 0; place < sizeof scenes / sizeof scenes[0]; place++) {
        CHECK_EQ_U64(test, most_starts(test, &scenes[place], true), 2);
    }
}

static void t_a_written_end_stays_as_it_is(ctest_t *test) {
    for (size_t place = 0; place < sizeof scenes / sizeof scenes[0]; place++) {
        uint64_t steps = live_twice(&scenes[place], UINT64_MAX, false, false).steps;
        life last = live_twice(&scenes[place], steps, true, false);
        CHECK(test, last.ended);
        CHECK_EQ_U64(test, last.starts, 1);
        CHECK(test, !live_twice(&scenes[place], steps - 1u, true, false).ended);
    }
}

static void settle_and_die(ctest_t *test, const scene *now, uint64_t first, uint64_t second) {
    keepkit *kit = keepkit_begin_world(now->program, 0);
    attemptfile_end end = {0};
    keepkit_clear("/sim/clear");
    keepkit_wall(now->wall_ms);
    (void)keepkit_fault(SIMFS_FAULT_DIE, first);
    run(now, 0);
    die(true, false);
    (void)keepkit_fault(SIMFS_FAULT_DIE, second);
    run(now, 1);
    die(false, false);
    run(now, 0);
    CHECK(test, keepkit_end(&end) && keepkit_digest_fits(&end));
    CHECK(test, keepkit_starts() <= 1u);
    CHECK_EQ_I64(test, kit->holder, -1);
    CHECK_EQ_I64(test, keepkit_settle(1), BOXKEEP_HAS_END);
}

static void t_two_deaths_and_a_settle_leave_one_end(ctest_t *test) {
    for (uint64_t first = 1; first <= FIRST_DEATHS; first++) {
        for (uint64_t second = 1; second <= SECOND_DEATHS; second++) {
            for (size_t place = 0; place < sizeof scenes / sizeof scenes[0]; place++) {
                settle_and_die(test, &scenes[place], first, second);
            }
        }
    }
}

CTEST_SUITE("boxkeep_death", {"two_deaths_and_a_settle_leave_one_end", t_two_deaths_and_a_settle_leave_one_end},
            {"a_death_at_every_file_step_starts_at_most_once", t_a_death_at_every_file_step_starts_at_most_once},
            {"the_check_sees_a_second_start", t_the_check_sees_a_second_start},
            {"a_written_end_stays_as_it_is", t_a_written_end_stays_as_it_is})
