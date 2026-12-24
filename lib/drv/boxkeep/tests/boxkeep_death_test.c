#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

typedef struct life {
    uint64_t steps;
    uint32_t starts;
    bool ended;
} life;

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

static life live_twice(uint64_t step, bool machine, bool started_is_lost) {
    keepkit *kit = keepkit_begin_world("/sim/talk", 0);
    attemptfile_end first = {0};
    attemptfile_end second = {0};
    uint64_t before = simfs_steps(&kit->disk);
    bool ended;
    (void)keepkit_fault(SIMFS_FAULT_DIE, step);
    if (keepkit_start(0) == BOXKEEP_RUNS) {
        (void)keepkit_live(0);
    }
    die(machine, started_is_lost);
    ended = keepkit_end(&first);
    if (keepkit_start(1) == BOXKEEP_RUNS) {
        (void)keepkit_live(1);
    }
    (void)keepkit_end(&second);
    return (life){simfs_steps(&kit->disk) - before, keepkit_starts(), ended && memcmp(&first, &second, sizeof first) == 0};
}

static uint32_t most_starts(ctest_t *test, bool started_is_lost) {
    uint32_t most = 0;
    uint64_t steps = live_twice(UINT64_MAX, false, false).steps;
    CHECK(test, steps >= 12u);
    for (uint64_t step = 1; step <= steps; step++) {
        for (uint32_t machine = 0; machine < 2u; machine++) {
            uint32_t starts = live_twice(step, machine == 1u, started_is_lost).starts;
            most = starts > most ? starts : most;
        }
    }
    return most;
}

static void t_a_death_at_every_file_step_starts_at_most_once(ctest_t *test) {
    CHECK_EQ_U64(test, most_starts(test, false), 1);
}

static void t_the_check_sees_a_second_start(ctest_t *test) {
    CHECK_EQ_U64(test, most_starts(test, true), 2);
}

static void t_a_written_end_stays_as_it_is(ctest_t *test) {
    uint64_t steps = live_twice(UINT64_MAX, false, false).steps;
    life last = live_twice(steps, true, false);
    CHECK(test, last.ended);
    CHECK_EQ_U64(test, last.starts, 1);
    CHECK(test, !live_twice(steps - 1u, true, false).ended);
}

CTEST_SUITE("boxkeep_death", {"a_death_at_every_file_step_starts_at_most_once", t_a_death_at_every_file_step_starts_at_most_once},
            {"the_check_sees_a_second_start", t_the_check_sees_a_second_start},
            {"a_written_end_stays_as_it_is", t_a_written_end_stays_as_it_is})
