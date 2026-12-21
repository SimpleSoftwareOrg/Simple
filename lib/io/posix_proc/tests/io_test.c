#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/io/posix_proc/tests/kit.h"

static void kit_running(ctest_t *test, pproc_t *proc) {
    pproc_kit_reset();
    CHECK(test, pproc_init(proc, &pproc_kit_sys, pproc_kit_token_ptr()));
    static char *const words[] = {"echo", "hello", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    pproc_start_t spec = {"/bin/echo", words, environment, 3, {0u, 0u, 0u}};
    CHECK_EQ_I64(test, pproc_start(proc, &spec), PPROC_OK);
    pproc_kit_state()->event_count = 0;
}

static void set_one(int kind, int64_t value) { pproc_kit_set(kind, &value, 1u); }

static void t_read_returns_bytes_then_eof(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc);
    pproc_kit_set_read_data("hello", 5u);
    int64_t values[] = {5, 0};
    pproc_kit_set(K_READ, values, 2u);
    unsigned char buffer[8] = {0};
    size_t count = 99;
    CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDOUT, (pproc_buffer_t){buffer, sizeof buffer}, &count), PPROC_OK);
    CHECK_EQ_U64(test, count, 5);
    CHECK_EQ_MEM(test, buffer, 5u, "hello", 5u);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[0].first, 10);
    CHECK_EQ_I64(test, state->events[0].second, 8);
    count = 99;
    CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDOUT, (pproc_buffer_t){buffer, sizeof buffer}, &count), PPROC_OK);
    CHECK_EQ_U64(test, count, 0);
}

static void t_read_stderr_uses_stderr_pipe(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc);
    pproc_kit_set_read_data("bad", 3u);
    set_one(K_READ, 3);
    unsigned char buffer[4] = {0};
    size_t count = 0;
    CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDERR, (pproc_buffer_t){buffer, sizeof buffer}, &count), PPROC_OK);
    CHECK_EQ_U64(test, count, 3);
    CHECK_EQ_MEM(test, buffer, 3u, "bad", 3u);
    CHECK_EQ_I64(test, pproc_kit_state()->events[0].first, 12);
}

static void t_read_would_block_and_interrupt_are_again(ctest_t *test) {
    const int errors[] = {EAGAIN, EWOULDBLOCK, EINTR};
    for (size_t index = 0; index < sizeof errors / sizeof errors[0]; index++) {
        pproc_t proc;
        kit_running(test, &proc);
        set_one(K_READ, -errors[index]);
        unsigned char buffer[4] = {0x5a, 0x5a, 0x5a, 0x5a};
        size_t count = 99;
        CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDOUT, (pproc_buffer_t){buffer, sizeof buffer}, &count),
                     PPROC_AGAIN);
        CHECK_EQ_U64(test, count, 99);
        CHECK_EQ_MEM(test, buffer, sizeof buffer, "\x5a\x5a\x5a\x5a", 4u);
        CHECK_EQ_I64(test, pproc_error(&proc), 0);
    }
}

static void t_read_hard_error_sets_errno(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc);
    set_one(K_READ, -EIO);
    unsigned char buffer[4] = {0};
    size_t count = 99;
    CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDOUT, (pproc_buffer_t){buffer, sizeof buffer}, &count),
                 PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
    CHECK_EQ_U64(test, count, 99);
    CHECK_EQ_U64(test, buffer[0], 0);
}

static void t_read_rejects_bad_arguments_without_seam_call(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc);
    unsigned char buffer[4] = {0};
    size_t count = 0;
    pproc_buffer_t good = {buffer, sizeof buffer};
    CHECK_EQ_I64(test, pproc_read(NULL, PPROC_STDOUT, good, &count), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDOUT, good, NULL), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDOUT, (pproc_buffer_t){NULL, 4u}, &count), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_read(&proc, PPROC_STDOUT, (pproc_buffer_t){buffer, 0u}, &count), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_read(&proc, (pproc_stream_t)7, good, &count), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
    pproc_t idle;
    CHECK(test, pproc_init(&idle, &pproc_kit_sys, pproc_kit_token_ptr()));
    CHECK_EQ_I64(test, pproc_read(&idle, PPROC_STDOUT, good, &count), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
}

static void t_int32_of_bounds(ctest_t *test) {
    const int64_t accepted[] = {0, 1, -1, INT32_MAX, -INT32_MAX};
    for (size_t index = 0; index < sizeof accepted / sizeof accepted[0]; index++) {
        int32_t converted = 77;
        CHECK(test, pproc_int32_of(accepted[index], &converted));
        CHECK_EQ_I64(test, converted, accepted[index]);
    }
    const int64_t refused[] = {INT64_C(2147483648), INT64_C(-2147483648)};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        int32_t converted = 77;
        CHECK(test, !pproc_int32_of(refused[index], &converted));
        CHECK_EQ_I64(test, converted, 77);
    }
    CHECK(test, !pproc_int32_of(0, NULL));
}

CTEST_SUITE("posix_proc_io",
    {"int32_of_bounds", t_int32_of_bounds},
    {"read_returns_bytes_then_eof", t_read_returns_bytes_then_eof},
    {"read_stderr_uses_stderr_pipe", t_read_stderr_uses_stderr_pipe},
    {"read_would_block_and_interrupt_are_again", t_read_would_block_and_interrupt_are_again},
    {"read_hard_error_sets_errno", t_read_hard_error_sets_errno},
    {"read_rejects_bad_arguments_without_seam_call", t_read_rejects_bad_arguments_without_seam_call})
