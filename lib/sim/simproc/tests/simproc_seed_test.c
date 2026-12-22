#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <linux/wait.h>
#include <sys/wait.h>

#include "ctest/ctest.h"
#include "lib/sim/simproc/tests/simkit.h"

enum { BLOCK_BYTES = 30000 };

static simkit first;
static simkit second;
static unsigned char block[BLOCK_BYTES];

static const simproc_chunk MIXED_CHUNKS[] = {{0u, block, BLOCK_BYTES, PPROC_STDOUT},
                                             {20u, "tail\n", 5u, PPROC_STDERR},
                                             {40u, block, BLOCK_BYTES, PPROC_STDOUT}};

static const simproc_program MIXED = {.path = "/bin/mixed-sim", .chunks = MIXED_CHUNKS, .chunk_count = 3u,
                                      .end = SIMPROC_EXITS, .code = 1, .end_ms = 60u};

static const simproc_program HANG = {.path = "/bin/hang-sim", .end = SIMPROC_HANGS};

static const char *const NAMES[] = {"/bin/p1",  "/bin/p2",  "/bin/p3",  "/bin/p4",  "/bin/p5",  "/bin/p6",
                                    "/bin/p7",  "/bin/p8",  "/bin/p9",  "/bin/p10", "/bin/p11", "/bin/p12",
                                    "/bin/p13", "/bin/p14", "/bin/p15", "/bin/p16"};

static const simproc_chunk EMPTY_CHUNKS[] = {{0u, "x", 0u, PPROC_STDOUT}};
static const simproc_chunk WIDE_CHUNKS[] = {{0u, "x", 65537u, PPROC_STDOUT}};
static const simproc_chunk THIRD_CHUNKS[] = {{0u, "x", 1u, 2u}};
static const simproc_chunk BACKWARDS_CHUNKS[] = {{10u, "x", 1u, PPROC_STDOUT}, {5u, "y", 1u, PPROC_STDOUT}};

static const simproc_program BAD_PROGRAMS[] = {
    {.path = "bin/relative"},
    {.path = "/bin/a", .chunks = EMPTY_CHUNKS, .chunk_count = 1u},
    {.path = "/bin/a", .chunks = WIDE_CHUNKS, .chunk_count = 1u},
    {.path = "/bin/a", .chunks = THIRD_CHUNKS, .chunk_count = 1u},
    {.path = "/bin/a", .chunks = BACKWARDS_CHUNKS, .chunk_count = 2u},
    {.path = "/bin/a", .chunk_count = 1u},
    {.path = "/bin/a", .end = 3u}};

static void run_mixed(ctest_t *test, simkit *kit, uint64_t seed) {
    memset(block, 'z', sizeof block);
    CHECK(test, simkit_init(kit, seed));
    CHECK(test, simproc_program_add(&kit->world, &MIXED));
    CHECK_EQ_I64(test, simkit_start(kit, "/bin/mixed-sim"), PPROC_OK);
    CHECK(test, simkit_run(kit, 1000u));
    CHECK_EQ_U64(test, kit->out_len, 2u * BLOCK_BYTES);
    CHECK_EQ_MEM(test, kit->err, kit->err_len, "tail\n", 5u);
    CHECK_EQ_I64(test, kit->exit_info.status, 1);
}

static bool same_log(const simkit *left, const simkit *right) {
    if (left->world.log_count != right->world.log_count || left->world.log_count > SIMPROC_LOG) {
        return false;
    }
    return memcmp(left->world.log, right->world.log, left->world.log_count * sizeof left->world.log[0]) == 0;
}

static void t_the_same_seed_gives_the_same_calls_at_the_same_times(ctest_t *test) {
    run_mixed(test, &first, 7u);
    run_mixed(test, &second, 7u);
    CHECK(test, same_log(&first, &second));
    CHECK_EQ_U64(test, first.reads, second.reads);
}

static void t_seed_zero_reads_each_chunk_whole(ctest_t *test) {
    run_mixed(test, &first, 0u);
    CHECK_EQ_U64(test, first.reads, 3u);
}

static void t_a_seed_splits_reads_into_the_same_bytes(ctest_t *test) {
    run_mixed(test, &first, 0u);
    run_mixed(test, &second, 7u);
    CHECK(test, second.reads > first.reads);
    CHECK_EQ_MEM(test, first.out, first.out_len, second.out, second.out_len);
}

static void t_another_seed_gives_other_read_sizes(ctest_t *test) {
    run_mixed(test, &first, 7u);
    run_mixed(test, &second, 8u);
    CHECK(test, !same_log(&first, &second));
    CHECK_EQ_MEM(test, first.out, first.out_len, second.out, second.out_len);
}

static void t_the_parent_death_kills_children_with_the_death_signal(ctest_t *test) {
    CHECK(test, simkit_init(&first, 0u));
    CHECK(test, simproc_program_add(&first.world, &HANG));
    CHECK_EQ_I64(test, simkit_start(&first, "/bin/hang-sim"), PPROC_OK);
    simproc_parent_died(&first.world);
    CHECK_EQ_U64(test, first.world.death_kills, 1u);
    CHECK_EQ_U64(test, first.world.orphans, 0u);
    CHECK_EQ_U64(test, first.world.parent_deaths, 1u);
    CHECK_EQ_I64(test, first.world.parent_pid, SIMPROC_FIRST_PARENT + 1);
    CHECK_EQ_U64(test, simproc_open_fds(&first.world), 0u);
    CHECK(test, simproc_child_of(&first.world, SIMPROC_FIRST_PID) == NULL);
    CHECK(test, pproc_init(&first.proc, simproc_table(), &first.world));
    CHECK_EQ_I64(test, simkit_start(&first, "/bin/hang-sim"), PPROC_OK);
    CHECK_EQ_I64(test, pproc_pid(&first.proc), SIMPROC_FIRST_PID + 1);
    CHECK_EQ_U64(test, simproc_starts(&first.world, "/bin/hang-sim"), 2u);
}

static uint32_t programs_added(simproc *world, const simproc_program *programs, uint32_t count) {
    uint32_t added = 0;
    for (uint32_t index = 0; index < count; index++) {
        added += simproc_program_add(world, &programs[index]) ? 1u : 0u;
    }
    return added;
}

static uint32_t names_added(simproc *world, uint32_t count) {
    uint32_t added = 0;
    for (uint32_t index = 0; index < count; index++) {
        added += simproc_program_add(world, &(simproc_program){.path = NAMES[index]}) ? 1u : 0u;
    }
    return added;
}

static void t_programs_are_checked_when_added(ctest_t *test) {
    simproc *world = &first.world;
    CHECK(test, simkit_init(&first, 0u));
    CHECK_EQ_U64(test, programs_added(world, BAD_PROGRAMS, 7u), 0u);
    CHECK(test, simproc_program_add(world, &(simproc_program){.path = "/bin/a"}));
    CHECK(test, !simproc_program_add(world, &(simproc_program){.path = "/bin/a"}));
    CHECK_EQ_U64(test, names_added(world, 15u), 15u);
    CHECK(test, !simproc_program_add(world, &(simproc_program){.path = NAMES[15]}));
}

static void t_calls_outside_a_start_are_refused(ctest_t *test) {
    const pproc_sys_t *table = simproc_table();
    pproc_wait_t waited;
    CHECK(test, simkit_init(&first, 0u));
    CHECK_EQ_I64(test, table->getpid(NULL), -EINVAL);
    CHECK_EQ_I64(test, table->dup2(&first.world, SIMPROC_FIRST_FD, 1), -EINVAL);
    CHECK_EQ_I64(test, table->execve(&first.world, "/bin/a", NULL, NULL), -EINVAL);
    CHECK_EQ_I64(test, table->exit(&first.world, 0), -EINVAL);
    CHECK_EQ_I64(test, table->close(&first.world, SIMPROC_FIRST_FD), -EBADF);
    CHECK_EQ_I64(test, table->wait4(&first.world, SIMPROC_FIRST_PID, WNOHANG, &waited), -ECHILD);
    CHECK_EQ_I64(test, table->waitid(&first.world, P_PID, SIMPROC_FIRST_PID, WEXITED), -ECHILD);
    CHECK_EQ_I64(test, table->getppid(&first.world), 1);
}

CTEST_SUITE("simproc_seed",
    {"the_same_seed_gives_the_same_calls_at_the_same_times", t_the_same_seed_gives_the_same_calls_at_the_same_times},
    {"seed_zero_reads_each_chunk_whole", t_seed_zero_reads_each_chunk_whole},
    {"a_seed_splits_reads_into_the_same_bytes", t_a_seed_splits_reads_into_the_same_bytes},
    {"another_seed_gives_other_read_sizes", t_another_seed_gives_other_read_sizes},
    {"the_parent_death_kills_children_with_the_death_signal",
     t_the_parent_death_kills_children_with_the_death_signal},
    {"programs_are_checked_when_added", t_programs_are_checked_when_added},
    {"calls_outside_a_start_are_refused", t_calls_outside_a_start_are_refused})
