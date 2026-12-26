#include "ctest/ctest.h"
#include "lib/drv/boxout/tests/boxkit.h"

enum { ROOMY = BOXKIT_DISK_BYTES, TURN_MS = 100, TURNS = 70, PIECE = 3 };

static uint64_t due_at(boxout_stream stream, uint64_t now_ms) {
    uint64_t count = 0;
    for (uint64_t turn = 1; turn <= TURNS && turn * TURN_MS + BOXKIT_WAIT_MS < now_ms; turn++) {
        count += turn % BOXOUT_STREAMS == (uint64_t)stream ? PIECE : 0u;
    }
    return count;
}

static void check_old_bytes(ctest_t *test, uint64_t now_ms) {
    for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
        uint64_t count = boxkit_on_disk(stream);
        CHECK(test, count >= due_at(stream, now_ms));
        CHECK(test, boxkit_holds(stream, count));
    }
}

static uint64_t live_until_crash(ctest_t *test, uint64_t step) {
    boxkit *kit = boxkit_disk();
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    CHECK(test, step == 0 || boxkit_fault(SIMFS_FAULT_DIE, step));
    for (uint64_t turn = 1; turn <= TURNS; turn++) {
        uint64_t now_ms = turn * TURN_MS;
        CHECK_EQ_U64(test, boxkit_add((boxout_stream)(turn % BOXOUT_STREAMS), PIECE, now_ms).code, BOXOUT_OK);
        if (step == 0) {
            check_old_bytes(test, now_ms);
        }
        if (boxout_flush(&kit->out, now_ms, false) != BOXOUT_OK) {
            CHECK(test, step > 0 && simfs_revive(&kit->disk));
            check_old_bytes(test, now_ms);
            return step;
        }
    }
    CHECK_EQ_U64(test, step, 0);
    return simfs_steps(&kit->disk);
}

static void t_output_is_on_disk_after_the_longest_wait(ctest_t *test) {
    uint64_t steps = live_until_crash(test, 0);
    CHECK(test, steps >= 10);
    for (uint64_t step = 1; step <= steps; step++) {
        CHECK_EQ_U64(test, live_until_crash(test, step), step);
    }
}

static void t_the_wait_ends_at_exactly_its_time(ctest_t *test) {
    boxkit *kit = boxkit_disk();
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    (void)boxkit_add(BOXOUT_ERRORS, 1, 500);
    (void)boxkit_add(BOXOUT_ERRORS, 1, 501);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 499 + BOXKIT_WAIT_MS, false), BOXOUT_OK);
    CHECK_EQ_U64(test, boxkit_on_disk(BOXOUT_ERRORS), 0);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 500 + BOXKIT_WAIT_MS, false), BOXOUT_OK);
    CHECK_EQ_U64(test, boxkit_on_disk(BOXOUT_ERRORS), 2);
    (void)boxkit_add(BOXOUT_ERRORS, 1, 3000);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 2999 + BOXKIT_WAIT_MS, false), BOXOUT_OK);
    CHECK_EQ_U64(test, boxkit_on_disk(BOXOUT_ERRORS), 2);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 3000 + BOXKIT_WAIT_MS, false), BOXOUT_OK);
    CHECK(test, boxkit_holds(BOXOUT_ERRORS, 3));
}

static void check_written_once(ctest_t *test, simfs_fault_t fault, uint64_t before) {
    for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
        boxkit *kit = boxkit_disk();
        CHECK(test, boxkit_begin(ROOMY, ROOMY));
        (void)boxkit_add(stream, (size_t)before, 1);
        CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
        (void)boxkit_add(stream, 50, 1);
        CHECK(test, simfs_fault(&kit->disk, &fault));
        CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_FAILED);
        CHECK(test, boxout_waits(&kit->out));
        CHECK_EQ_U64(test, boxout_room(&kit->out, stream), BOXOUT_BUFFER_BYTES - 50);
        CHECK_EQ_U64(test, boxkit_add(stream, 25, 1).code, BOXOUT_OK);
        CHECK(test, boxkit_fault(SIMFS_FAULT_NONE, 0));
        CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
        CHECK(test, !boxout_waits(&kit->out));
        CHECK(test, boxkit_holds(stream, before + 75u));
    }
}

static void t_a_failed_append_is_written_once_later(ctest_t *test) {
    static const simfs_fault_t faults[] = {{SIMFS_FAULT_NO_SPACE, 30},   {SIMFS_FAULT_FSYNC_IO, 1},     {SIMFS_FAULT_TORN_APPEND, 0},
                                           {SIMFS_FAULT_TORN_APPEND, 1}, {SIMFS_FAULT_TORN_APPEND, 49}, {SIMFS_FAULT_CRASH, 1},
                                           {SIMFS_FAULT_CRASH, 2}};
    for (size_t place = 0; place < sizeof faults / sizeof faults[0]; place++) {
        check_written_once(test, faults[place], 0);
        check_written_once(test, faults[place], 20);
    }
}

static void t_a_failed_mend_is_tried_again(ctest_t *test) {
    boxkit *kit = boxkit_disk();
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    (void)boxkit_add(BOXOUT_OUTPUT, 40, 1);
    CHECK(test, boxkit_fault(SIMFS_FAULT_TORN_APPEND, 13));
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_FAILED);
    CHECK_EQ_U64(test, boxkit_on_disk(BOXOUT_OUTPUT), 13);
    CHECK(test, boxkit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_FAILED);
    CHECK_EQ_U64(test, boxkit_on_disk(BOXOUT_OUTPUT), 13);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
    CHECK(test, boxkit_holds(BOXOUT_OUTPUT, 40));
}

static void t_a_full_disk_stops_one_stream_and_not_the_other(ctest_t *test) {
    boxkit *kit = boxkit_disk();
    boxout_took took;
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    CHECK(test, boxkit_fault(SIMFS_FAULT_NO_SPACE, 100));
    took = boxkit_add(BOXOUT_OUTPUT, BOXOUT_BUFFER_BYTES + 10, 1);
    CHECK_EQ_U64(test, took.code, BOXOUT_FAILED);
    CHECK_EQ_U64(test, took.taken, BOXOUT_BUFFER_BYTES);
    CHECK_EQ_U64(test, boxout_room(&kit->out, BOXOUT_OUTPUT), 0);
    took = boxkit_add(BOXOUT_OUTPUT, 10, 1);
    CHECK_EQ_U64(test, took.code, BOXOUT_FAILED);
    CHECK_EQ_U64(test, took.taken, 0);
    (void)boxkit_add(BOXOUT_ERRORS, 100, 1);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_FAILED);
    CHECK(test, boxkit_holds(BOXOUT_ERRORS, 100));
    CHECK(test, boxkit_fault(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_U64(test, boxkit_add(BOXOUT_OUTPUT, 10, 1).code, BOXOUT_OK);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
    CHECK(test, boxkit_holds(BOXOUT_OUTPUT, BOXOUT_BUFFER_BYTES + 10));
}

CTEST_SUITE("boxout_disk_test", {"output_is_on_disk_after_the_longest_wait", t_output_is_on_disk_after_the_longest_wait},
            {"the_wait_ends_at_exactly_its_time", t_the_wait_ends_at_exactly_its_time},
            {"a_failed_append_is_written_once_later", t_a_failed_append_is_written_once_later},
            {"a_failed_mend_is_tried_again", t_a_failed_mend_is_tried_again},
            {"a_full_disk_stops_one_stream_and_not_the_other", t_a_full_disk_stops_one_stream_and_not_the_other})
