#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simproc/tests/simkit.h"

enum {
    SIM_BIG_INPUT = 1048576,
    SIM_PIECE = 65536,
    SIM_SMALL = 4096
};

static simkit kit;
static simkit other;
static unsigned char input_bytes[SIM_BIG_INPUT];

static const simproc_chunk READER_CHUNKS[] = {{0u, "done\n", 5u, PPROC_STDOUT}};

static const simproc_program READER = {
    .path = "/bin/reader-sim", .chunks = READER_CHUNKS, .chunk_count = 1u, .end = SIMPROC_EXITS,
    .code = 3, .reads_input = true
};

static const simproc_program EARLY = {
    .path = "/bin/early-sim", .end = SIMPROC_EXITS, .code = 4
};

static const simproc_program DEAF = {
    .path = "/bin/deaf-sim", .end = SIMPROC_EXITS, .end_ms = 1000u
};

static const simproc_program HOLDING = {
    .path = "/bin/holding-sim", .end = SIMPROC_EXITS, .hold_ms = 500u
};

static void fill_input(void) {
    for (size_t index = 0; index < SIM_BIG_INPUT; index++) {
        input_bytes[index] = (unsigned char)(index & 0xffu);
    }
}

static uint32_t send_all(ctest_t *test, simkit *target, uint64_t seed) {
    CHECK(test, simkit_init(target, seed));
    CHECK(test, simproc_program_add(&target->world, &READER));
    CHECK_EQ_I64(test, simkit_start_input(target, "/bin/reader-sim"), PPROC_OK);
    size_t sent = 0;
    uint32_t pieces = 0;
    while (sent < SIM_BIG_INPUT) {
        size_t left = SIM_BIG_INPUT - sent;
        size_t written = 0;
        CHECK_EQ_I64(test, pproc_write(&target->proc, (pproc_piece_t){input_bytes + sent, left}, &written),
                     PPROC_OK);
        if (seed != 0u) {
            CHECK(test, written >= (left < SIM_SMALL ? left : SIM_SMALL));
        } else {
            CHECK_EQ_U64(test, written, SIM_PIECE);
        }
        sent += written;
        pieces++;
    }
    CHECK_EQ_U64(test, simproc_child_of(&target->world, SIMPROC_FIRST_PID)->input_len, SIM_BIG_INPUT);
    return pieces;
}

static void t_a_program_ends_after_the_end_of_its_input(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &READER));
    CHECK_EQ_I64(test, simkit_start_input(&kit, "/bin/reader-sim"), PPROC_OK);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){"hello\n", 6u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 6u);
    CHECK(test, !simkit_run(&kit, 100u));
    CHECK_EQ_I64(test, pproc_end_input(&kit.proc), PPROC_OK);
    CHECK(test, simkit_run(&kit, 100u));
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "done\n", 5u);
    CHECK_EQ_I64(test, kit.exit_info.status, 3);
    const simproc_child *child = simproc_child_of(&kit.world, SIMPROC_FIRST_PID);
    CHECK_EQ_U64(test, child->input_len, 6u);
    CHECK_EQ_U64(test, child->input_waiting, 0u);
    CHECK_EQ_MEM(test, child->input_text, 6u, "hello\n", 6u);
    CHECK(test, child->input_ended);
    CHECK_EQ_I64(test, pproc_close(&kit.proc), PPROC_OK);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
}

static void t_one_mebibyte_goes_through(ctest_t *test) {
    fill_input();
    CHECK_EQ_U64(test, send_all(test, &kit, 0u), 16u);
    CHECK(test, send_all(test, &other, 7u) > 16u);
}

static void check_deaf_first(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &DEAF));
    CHECK_EQ_I64(test, simkit_start_input(&kit, "/bin/deaf-sim"), PPROC_OK);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){input_bytes, 40000u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 40000u);
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){input_bytes, 40000u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 25536u);
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){input_bytes, 5000u}, &written), PPROC_AGAIN);
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){input_bytes, 1u}, &written), PPROC_AGAIN);
}

static void check_deaf_second(ctest_t *test) {
    CHECK(test, simkit_init(&other, 0u));
    CHECK(test, simproc_program_add(&other.world, &DEAF));
    CHECK_EQ_I64(test, simkit_start_input(&other, "/bin/deaf-sim"), PPROC_OK);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&other.proc, (pproc_piece_t){input_bytes, 65000u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 65000u);
    CHECK_EQ_I64(test, pproc_write(&other.proc, (pproc_piece_t){input_bytes, 1000u}, &written), PPROC_AGAIN);
    CHECK_EQ_I64(test, pproc_write(&other.proc, (pproc_piece_t){input_bytes, 5000u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 536u);
    CHECK_EQ_I64(test, pproc_write(&other.proc, (pproc_piece_t){input_bytes, 1u}, &written), PPROC_AGAIN);
    simkit_advance(&other, 1000u);
    CHECK_EQ_I64(test, pproc_write(&other.proc, (pproc_piece_t){input_bytes, 1u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&other.proc), EPIPE);
}

static void t_a_program_that_does_not_read_fills_its_pipe(ctest_t *test) {
    check_deaf_first(test);
    check_deaf_second(test);
}

static void t_a_program_that_ends_early_gives_its_own_result(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &EARLY));
    CHECK_EQ_I64(test, simkit_start_input(&kit, "/bin/early-sim"), PPROC_OK);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){"x", 1u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EPIPE);
    CHECK(test, simkit_run(&kit, 100u));
    CHECK_EQ_I64(test, kit.exit_info.status, 4);
    CHECK_EQ_I64(test, pproc_close(&kit.proc), PPROC_OK);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
}

static void t_held_pipes_still_take_input(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &HOLDING));
    CHECK_EQ_I64(test, simkit_start_input(&kit, "/bin/holding-sim"), PPROC_OK);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){"0123456789", 10u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 10u);
    simkit_advance(&kit, 500u);
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){"0123456789", 10u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EPIPE);
}

static uint32_t count_log(const simproc *world, uint32_t call) {
    uint32_t count = 0;
    uint32_t limit = world->log_count < SIMPROC_LOG ? world->log_count : SIMPROC_LOG;
    for (uint32_t index = 0; index < limit; index++) {
        count += world->log[index].call == call ? 1u : 0u;
    }
    return count;
}

static void t_without_input_nothing_is_new(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &READER));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/reader-sim"), PPROC_OK);
    CHECK(test, simkit_run(&kit, 100u));
    CHECK_EQ_I64(test, kit.exit_info.status, 3);
    CHECK(test, !simproc_child_of(&kit.world, SIMPROC_FIRST_PID)->input);
    CHECK_EQ_U64(test, count_log(&kit.world, SIMPROC_CALL_PIPE2), 3u);
    CHECK_EQ_U64(test, count_log(&kit.world, SIMPROC_CALL_WRITE), 0u);
}

static void t_a_failed_start_closes_the_input(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &READER));
    simproc_fault_arm(&kit.world, &(simproc_fault){SIMPROC_CALL_PIPE2, 3u, EMFILE});
    CHECK_EQ_I64(test, simkit_start_input(&kit, "/bin/reader-sim"), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EMFILE);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
    simproc_fault_arm(&kit.world, &(simproc_fault){SIMPROC_CALL_EXECVE, 0u, ENOEXEC});
    CHECK_EQ_I64(test, simkit_start_input(&kit, "/bin/reader-sim"), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), ENOEXEC);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
}

static void t_a_failed_write_is_an_error_of_that_write_only(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &READER));
    CHECK_EQ_I64(test, simkit_start_input(&kit, "/bin/reader-sim"), PPROC_OK);
    size_t written = 0;
    simproc_fault_arm(&kit.world, &(simproc_fault){SIMPROC_CALL_WRITE, 0u, EIO});
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){"hi", 2u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EIO);
    simproc_fault_arm(&kit.world, &(simproc_fault){SIMPROC_CALL_WRITE, 0u, EINTR});
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){"hi", 2u}, &written), PPROC_AGAIN);
    CHECK_EQ_I64(test, pproc_write(&kit.proc, (pproc_piece_t){"hi", 2u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 2u);
}

static void t_our_side_cannot_read_the_input_back(ctest_t *test) {
    const pproc_sys_t *table = simproc_table();
    static char *const words[] = {"reader", NULL};
    static char *const environment[] = {NULL};
    int32_t ends[2] = {-1, -1};
    unsigned char byte = 0;
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &READER));
    CHECK_EQ_I64(test, table->pipe2(&kit.world, ends, 0), 0);
    CHECK_EQ_I64(test, table->fork(&kit.world), 0);
    CHECK_EQ_I64(test, table->dup2(&kit.world, ends[0], 0), 0);
    CHECK_EQ_I64(test, table->execve(&kit.world, "/bin/reader-sim", words, environment), SIMPROC_FIRST_PID);
    CHECK_EQ_I64(test, table->read(&kit.world, ends[0], &byte, 1u), -EBADF);
}

static bool same_input_log(const simkit *left, const simkit *right) {
    if (left->world.log_count != right->world.log_count || left->world.log_count > SIMPROC_LOG) {
        return false;
    }
    return memcmp(left->world.log, right->world.log, left->world.log_count * sizeof left->world.log[0]) == 0;
}

static void t_the_same_seed_gives_the_same_log(ctest_t *test) {
    fill_input();
    (void)send_all(test, &kit, 7u);
    (void)send_all(test, &other, 7u);
    CHECK(test, same_input_log(&kit, &other));
}

CTEST_SUITE("simproc_input",
    {"a_program_ends_after_the_end_of_its_input", t_a_program_ends_after_the_end_of_its_input},
    {"one_mebibyte_goes_through", t_one_mebibyte_goes_through},
    {"a_program_that_does_not_read_fills_its_pipe", t_a_program_that_does_not_read_fills_its_pipe},
    {"a_program_that_ends_early_gives_its_own_result", t_a_program_that_ends_early_gives_its_own_result},
    {"held_pipes_still_take_input", t_held_pipes_still_take_input},
    {"without_input_nothing_is_new", t_without_input_nothing_is_new},
    {"a_failed_start_closes_the_input", t_a_failed_start_closes_the_input},
    {"a_failed_write_is_an_error_of_that_write_only", t_a_failed_write_is_an_error_of_that_write_only},
    {"our_side_cannot_read_the_input_back", t_our_side_cannot_read_the_input_back},
    {"the_same_seed_gives_the_same_log", t_the_same_seed_gives_the_same_log})
