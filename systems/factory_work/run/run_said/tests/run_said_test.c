#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_said/tests/said_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { RUN = 1000, NEXT = 2000, ROOM = 9000, HASH_TEXT = 64 };

static const char message[] = "All five items are met.";
static unsigned char room[ROOM];
static char stored[SAID_BYTES_MAX];
static size_t stored_len;

static void ended_run(ctest_t *test, uint32_t chunks) {
    CHECK(test, said_bench_open());
    CHECK_EQ_I64(test, said_bench_run(RUN), EVTEST_OK);
    for (uint32_t index = 0; index < chunks; index++) CHECK_EQ_I64(test, said_bench_chunk(RUN, PROC_STREAM_STDOUT, index), EVTEST_OK);
    CHECK_EQ_I64(test, said_bench_chunk(RUN, PROC_STREAM_STDERR, 0), EVTEST_OK);
}

static bool taken_list(said_list_head *head) {
    size_t len = 0;
    if (!said_bench_copy(RUN_IO_BLOB_PART, room, sizeof room, &len)) return false;
    return said_list_open((core_str_t){(const char *)room + sizeof(io_blob_part), len - sizeof(io_blob_part)}, head);
}

static bool is_chunk(uint32_t place, uint32_t number) {
    uint8_t hash[SAID_HASH_BYTES];
    said_bench_hash(number, hash);
    return memcmp(room + sizeof(io_blob_part) + SAID_LIST_HEAD + (size_t)place * SAID_HASH_BYTES, hash, sizeof hash) == 0;
}

static run_said_ready taken_ready(ctest_t *test) {
    run_said_ready ready = {.run_id = 0};
    size_t len = 0;
    CHECK_EQ_U64(test, said_bench_kinds(RUN_SAID_READY), 1u);
    CHECK(test, said_bench_copy(RUN_SAID_READY, &ready, sizeof ready, &len));
    return ready;
}

static void check_unread(ctest_t *test, uint8_t status) {
    run_said_ready ready = taken_ready(test);
    CHECK(test, ready.run_id == RUN && ready.status == status && ready.bytes == 0u && ready.commands == 0u);
    CHECK_EQ_U64(test, run_said_find(said_bench_table(), RUN), RUN_SAID_SLOTS);
}

static void storing_run(ctest_t *test) {
    ended_run(test, 2);
    CHECK_EQ_I64(test, said_bench_exit(RUN, 2, 0), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_WANTED), 0u);
}

static void reading_run(ctest_t *test) {
    storing_run(test);
    CHECK_EQ_I64(test, said_bench_blob(RUN, IO_STORED_OK), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_WANTED), 1u);
}

static void write_said(uint8_t whole) {
    said_facts facts = {.mark = said_facts_mark, .message = SAID_MESSAGE, .whole = whole, .commands = 62, .failed = 9,
                        .message_bytes = sizeof message - 1u, .message_shown = sizeof message - 1u};
    core_buf_t text;
    (void)core_buf_init(&text, stored, sizeof stored);
    said_put_facts(&text, &facts, message);
    stored_len = core_buf_len(&text);
}

static void t_the_list_is_stored_when_the_agent_ends(ctest_t *test) {
    said_list_head head;
    ended_run(test, 2);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_IO_BLOB_PART), 0u);
    CHECK_EQ_I64(test, said_bench_exit(RUN, 2, 0), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_IO_BLOB_CLOSE), 1u);
    CHECK(test, taken_list(&head) && head.chunks == 2u && head.whole == 1u && head.ended == 1u);
    CHECK(test, is_chunk(0, 0) && is_chunk(1, 1));
}

static void t_a_harvest_changes_nothing(ctest_t *test) {
    storing_run(test);
    CHECK_EQ_I64(test, said_bench_exit(steps_id(RUN, STEPS_HARVEST), 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, said_bench_blob(RUN, IO_STORED_OK), EVTEST_OK);
    CHECK_EQ_I64(test, said_bench_exit(steps_id(RUN, STEPS_SCAN), 1, 0), EVTEST_OK);
    CHECK(test, said_bench_kinds(RUN_WANTED) == 0u && said_bench_kinds(RUN_SAID_READY) == 0u);
    CHECK(test, run_said_index(said_bench_table(), RUN, RUN_SAID_SLOT_READING) < RUN_SAID_SLOTS);
}

static void t_a_program_without_a_place_ends_it(ctest_t *test) {
    storing_run(test);
    for (uint64_t index = 0; index < RUN_KEEP_ACTIVE_MAX; index++) CHECK_EQ_I64(test, said_bench_run(NEXT + index), EVTEST_OK);
    CHECK_EQ_I64(test, said_bench_blob(RUN, IO_STORED_OK), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_REFUSED), 1u);
    check_unread(test, RUN_SAID_BUSY);
    CHECK_EQ_I64(test, said_bench_refold(), EVTEST_OK);
}

static void t_the_program_gets_the_list_by_its_hash(ctest_t *test) {
    static const char tail[] = "factory-saidhooks01000000555555555555555555555555555555555555555555555555555555555555";
    run_wanted want;
    size_t len = 0;
    reading_run(test);
    CHECK(test, said_bench_copy(RUN_WANTED, room, sizeof room, &len));
    memcpy(&want, room, sizeof want);
    CHECK(test, want.run_id == steps_id(RUN, STEPS_SAID) && want.task_id == SAID_BENCH_TASK && want.arg_count == 1u);
    CHECK(test, want.program_bytes == 12u && want.cwd_bytes == 5u && want.args_bytes == HASH_TEXT + 1u);
    CHECK_EQ_U64(test, len, sizeof want + 12u + 5u + HASH_TEXT + 1u);
    CHECK_EQ_MEM(test, room + sizeof want, 40u, tail, 40u);
    CHECK_EQ_U64(test, room[len - 1u], 0u);
}

static void t_what_was_read_is_announced_once(ctest_t *test) {
    run_said_ready ready;
    reading_run(test);
    write_said(1);
    CHECK_EQ_I64(test, said_bench_output(RUN, PROC_STREAM_STDOUT, stored, stored_len), EVTEST_OK);
    ready = taken_ready(test);
    CHECK(test, ready.run_id == RUN && ready.status == RUN_SAID_WHOLE && ready.message == SAID_MESSAGE);
    CHECK(test, ready.commands == 62u && ready.failed == 9u && ready.message_bytes == sizeof message - 1u && ready.bytes == stored_len);
    CHECK_EQ_I64(test, said_bench_exit(steps_id(RUN, STEPS_SAID), 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_SAID_READY), 0u);
    CHECK_EQ_I64(test, said_bench_refold(), EVTEST_OK);
}

static void t_nothing_is_announced_when_the_check_failed(ctest_t *test) {
    static const uint16_t ends[] = {RUN_PROC_EXITED, RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_PROC_START_REFUSED};
    uint64_t step = steps_id(RUN, STEPS_SAID);
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        reading_run(test);
        if (ends[index] == RUN_PROC_EXITED) CHECK_EQ_I64(test, said_bench_exit(step, 0, 0), EVTEST_OK);
        else CHECK_EQ_I64(test, said_bench_end(ends[index], step, 0), EVTEST_OK);
        check_unread(test, RUN_SAID_UNREAD);
    }
}

static void t_an_output_that_does_not_fit_is_not_announced(ctest_t *test) {
    reading_run(test);
    write_said(1);
    CHECK_EQ_I64(test, said_bench_output(RUN, PROC_STREAM_STDOUT, stored, stored_len - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_SAID_READY), 0u);
    CHECK_EQ_I64(test, said_bench_exit(steps_id(RUN, STEPS_SAID), 1, 0), EVTEST_OK);
    check_unread(test, RUN_SAID_UNREAD);
    reading_run(test);
    CHECK_EQ_I64(test, said_bench_output(RUN, PROC_STREAM_STDOUT, NULL, stored_len), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_SAID_READY), 0u);
}

static void t_errors_of_the_program_are_not_its_words(ctest_t *test) {
    reading_run(test);
    write_said(1);
    CHECK_EQ_I64(test, said_bench_output(RUN, PROC_STREAM_STDERR, stored, stored_len), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_SAID_READY), 0u);
}

static void t_a_list_that_cannot_be_stored_ends_it(ctest_t *test) {
    storing_run(test);
    CHECK_EQ_I64(test, said_bench_blob(RUN, IO_STORED_OK + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_WANTED), 0u);
    check_unread(test, RUN_SAID_UNREAD);
}

static void t_more_chunks_than_fit_keep_the_newest(ctest_t *test) {
    said_list_head head;
    ended_run(test, SAID_CHUNKS_MAX + 3u);
    CHECK_EQ_I64(test, said_bench_exit(RUN, SAID_CHUNKS_MAX + 3u, 0), EVTEST_OK);
    CHECK(test, taken_list(&head) && head.chunks == SAID_CHUNKS_MAX && head.whole == 0u && head.ended == 1u);
    CHECK(test, is_chunk(0, 3) && is_chunk(SAID_CHUNKS_MAX - 1u, SAID_CHUNKS_MAX + 2u));
}

static void check_end_missing(ctest_t *test) {
    said_list_head head;
    CHECK(test, taken_list(&head) && head.whole == 1u && head.ended == 0u);
}

static void t_a_missing_end_is_told_to_the_program(ctest_t *test) {
    ended_run(test, 2);
    CHECK_EQ_I64(test, said_bench_exit(RUN, 2, PROC_CUT_STDOUT), EVTEST_OK);
    check_end_missing(test);
    ended_run(test, 2);
    CHECK_EQ_I64(test, said_bench_exit(RUN, 3, 0), EVTEST_OK);
    check_end_missing(test);
    ended_run(test, 2);
    CHECK_EQ_I64(test, said_bench_chunk(RUN, PROC_STREAM_STDOUT, 3), EVTEST_OK);
    CHECK_EQ_I64(test, said_bench_exit(RUN, 2, 0), EVTEST_OK);
    check_end_missing(test);
    ended_run(test, 2);
    CHECK_EQ_I64(test, said_bench_end(RUN_PROC_UNKNOWN, RUN, 0), EVTEST_OK);
    check_end_missing(test);
}

static void t_a_stopped_run_is_read_too(ctest_t *test) {
    static const uint16_t ends[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT};
    said_list_head head;
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        ended_run(test, 1);
        CHECK_EQ_I64(test, said_bench_end(ends[index], RUN, 1), EVTEST_OK);
            CHECK(test, taken_list(&head) && head.chunks == 1u && head.ended == 1u);
    }
}

static void t_a_run_that_never_started_is_not_read(ctest_t *test) {
    CHECK(test, said_bench_open());
    CHECK(test, said_bench_kinds(RUN_IO_BLOB_PART) == 0u && said_bench_kinds(RUN_WANTED) == 0u);
}

static void t_a_step_takes_no_place(ctest_t *test) {
    CHECK(test, said_bench_open());
    CHECK_EQ_I64(test, said_bench_run(steps_id(RUN, STEPS_HARVEST)), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_table()->slots[0].state, RUN_SAID_SLOT_FREE);
}

static void t_a_restart_ends_what_was_open(ctest_t *test) {
    reading_run(test);
    CHECK_EQ_I64(test, said_bench_restart(), EVTEST_OK);
    check_unread(test, RUN_SAID_RESTARTED);
    CHECK_EQ_I64(test, said_bench_refold(), EVTEST_OK);
    storing_run(test);
    CHECK_EQ_I64(test, said_bench_restart(), EVTEST_OK);
    check_unread(test, RUN_SAID_RESTARTED);
}

static void t_a_run_lost_by_a_restart_has_its_reason(ctest_t *test) {
    ended_run(test, 2);
    CHECK_EQ_I64(test, said_bench_restart(), EVTEST_OK);
    check_unread(test, RUN_SAID_RESTARTED);
    CHECK_EQ_I64(test, said_bench_exit(RUN, 2, 0), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_IO_BLOB_PART), 0u);
}

static void old_run(ctest_t *test, uint64_t run_id, uint16_t kind) {
    CHECK_EQ_I64(test, said_bench_run(run_id), EVTEST_OK);
    CHECK_EQ_I64(test, said_bench_chunk(run_id, PROC_STREAM_STDOUT, 0), EVTEST_OK);
    if (kind == RUN_PROC_EXITED) CHECK_EQ_I64(test, said_bench_exit(run_id, 1, 0), EVTEST_OK);
    else CHECK_EQ_I64(test, said_bench_end(kind, run_id, 1), EVTEST_OK);
    CHECK_EQ_U64(test, run_said_find(said_bench_table(), run_id), RUN_SAID_SLOTS);
}

static void t_a_log_from_before_leaves_no_run_behind(ctest_t *test) {
    static const uint16_t ends[] = {RUN_PROC_EXITED, RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_LOST};
    said_list_head head;
    CHECK(test, said_bench_open());
    said_bench_replay(true);
    for (uint64_t index = 0; index < RUN_SAID_SLOTS * 2u; index++) {
        old_run(test, NEXT + index, ends[index % (sizeof ends / sizeof ends[0])]);
    }
    said_bench_replay(false);
    CHECK_EQ_I64(test, said_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, said_bench_kinds(RUN_SAID_READY), 0u);
    CHECK_EQ_I64(test, said_bench_run(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, said_bench_exit(RUN, 0, 0), EVTEST_OK);
    CHECK(test, taken_list(&head) && run_said_index(said_bench_table(), RUN, RUN_SAID_SLOT_STORING) < RUN_SAID_SLOTS);
    CHECK_EQ_I64(test, said_bench_refold(), EVTEST_OK);
}

static void t_no_run_loses_its_place_to_a_newer_one(ctest_t *test) {
    CHECK(test, said_bench_open());
    for (uint64_t index = 0; index < RUN_SAID_SLOTS; index++) {
        CHECK_EQ_I64(test, said_bench_run(RUN + index), EVTEST_OK);
        CHECK_EQ_I64(test, said_bench_exit(RUN + index, 0, 0), EVTEST_OK);
    }
    CHECK_EQ_I64(test, said_bench_run(NEXT), EVTEST_OK);
    CHECK(test, run_said_index(said_bench_table(), RUN, RUN_SAID_SLOT_STORING) < RUN_SAID_SLOTS);
    CHECK_EQ_U64(test, run_said_find(said_bench_table(), NEXT), RUN_SAID_SLOTS);
}

CTEST_SUITE("run_said", {"the_list_is_stored_when_the_agent_ends", t_the_list_is_stored_when_the_agent_ends},
            {"a_harvest_changes_nothing", t_a_harvest_changes_nothing},
            {"a_program_without_a_place_ends_it", t_a_program_without_a_place_ends_it},
            {"the_program_gets_the_list_by_its_hash", t_the_program_gets_the_list_by_its_hash},
            {"what_was_read_is_announced_once", t_what_was_read_is_announced_once},
            {"nothing_is_announced_when_the_check_failed", t_nothing_is_announced_when_the_check_failed},
            {"an_output_that_does_not_fit_is_not_announced", t_an_output_that_does_not_fit_is_not_announced},
            {"errors_of_the_program_are_not_its_words", t_errors_of_the_program_are_not_its_words},
            {"a_list_that_cannot_be_stored_ends_it", t_a_list_that_cannot_be_stored_ends_it},
            {"more_chunks_than_fit_keep_the_newest", t_more_chunks_than_fit_keep_the_newest},
            {"a_missing_end_is_told_to_the_program", t_a_missing_end_is_told_to_the_program},
            {"a_stopped_run_is_read_too", t_a_stopped_run_is_read_too},
            {"a_run_that_never_started_is_not_read", t_a_run_that_never_started_is_not_read},
            {"a_step_takes_no_place", t_a_step_takes_no_place},
            {"a_restart_ends_what_was_open", t_a_restart_ends_what_was_open},
            {"a_run_lost_by_a_restart_has_its_reason", t_a_run_lost_by_a_restart_has_its_reason},
            {"a_log_from_before_leaves_no_run_behind", t_a_log_from_before_leaves_no_run_behind},
            {"no_run_loses_its_place_to_a_newer_one", t_no_run_loses_its_place_to_a_newer_one})
