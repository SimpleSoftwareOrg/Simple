#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"

enum { RENAME_FIRST = 1, RENAME_SECOND = 2, RENAME_THIRD = 3, RENAME_OTHER_ROOT = 3, RENAME_RUN = 42, RENAME_WEEK_S = 604800 };

static const char rename_in_use[] = "mirror";
static const char rename_aside_now[] = "mirror.aside-20231114T221320Z";
static const char rename_aside_old[] = "mirror.aside-20230901T000000Z";
static char rename_chunk[DISK_BENCH_CHUNK_MAX];

static void rename_send(ctest_t *test, const core_buf_t *buf) {
    CHECK_EQ_I64(test, disk_bench_output(disk_bench_step_id(), PROC_STREAM_STDOUT, 1u, core_buf_str(buf)), EVTEST_OK);
}

static void rename_open(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    CHECK(test, disk_bench_next_look(1u));
    CHECK(test, core_buf_init(&buf, rename_chunk, sizeof rename_chunk));
    CHECK(test, disk_bench_put_free(&buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    CHECK(test, disk_bench_put_free(&buf, RENAME_OTHER_ROOT, UINT64_C(50) * DISK_BENCH_GIB, "/srv/other"));
    rename_send(test, &buf);
}

static void rename_read(ctest_t *test, uint8_t root, uint64_t number, const char *name) {
    size_t len = strlen(name);
    core_buf_t buf;
    diskline line = {.kind = DISKLINE_SIZE, .root = root, .number = number, .state = DISKLINE_STATE_WHOLE, .bytes = 1000u,
                     .entries = 4u, .newest_us = disk_bench_t0, .took_ms = 100u, .name_len = len & UINT8_MAX};
    CHECK(test, len <= DISKLINE_NAME_MAX);
    memcpy(line.name, name, len);
    CHECK(test, core_buf_init(&buf, rename_chunk, sizeof rename_chunk));
    CHECK(test, diskline_write(&buf, &line));
    rename_send(test, &buf);
}

static void rename_found(ctest_t *test, uint64_t number, const char *name) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rename_chunk, sizeof rename_chunk));
    CHECK(test, disk_bench_put_found(&buf, number, 0u, name));
    rename_send(test, &buf);
}

static void check_named(ctest_t *test, uint64_t number, uint8_t label, uint8_t reason) {
    const disk_book_row *row = disk_book_find(&disk_bench_state()->book, number);
    run_disk_size record = {0};
    const unsigned char *payload = NULL;
    ev_head head;
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 1u);
    CHECK(test, disk_bench_nth_output(RUN_DISK_SIZE, 0u, &head, &payload));
    CHECK(test, row != NULL);
    if (payload == NULL || row == NULL) return;
    memcpy(&record, payload, sizeof record);
    CHECK_EQ_U64(test, record.number, number);
    CHECK_EQ_U64(test, record.label, label);
    CHECK_EQ_U64(test, record.reason, reason);
    CHECK_EQ_U64(test, row->label, label);
    CHECK_EQ_U64(test, row->reason, reason);
}

static void rename_done(ctest_t *test) {
    CHECK_EQ_U64(test, disk_bench_odd(), 0u);
    CHECK_EQ_I64(test, disk_bench_refold(), EVTEST_OK);
}

static void run_begins(ctest_t *test) {
    run_answered event = {.run_id = RENAME_RUN, .issue = 7u, .verb = RUN_VERB_START, .source = RUN_SOURCE_TOOL,
                          .answer = RUN_ANSWER_TAKEN};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_ANSWERED, &event, sizeof event), EVTEST_OK);
}

static void run_is_over(ctest_t *test) {
    run_brief_failed event = {.run_id = RENAME_RUN, .task_id = 1u, .reason = 1u};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_BRIEF_FAILED, &event, sizeof event), EVTEST_OK);
}

static void t_a_garbage_folder_put_back_in_use_loses_the_label(ctest_t *test) {
    rename_open(test);
    disk_bench_advance(RENAME_WEEK_S);
    rename_read(test, 0u, RENAME_FIRST, rename_in_use);
    rename_read(test, 0u, RENAME_SECOND, rename_aside_old);
    check_named(test, RENAME_SECOND, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_CHANGED);
    rename_read(test, 0u, RENAME_SECOND, rename_aside_old);
    check_named(test, RENAME_SECOND, RUN_DISK_LABEL_GARBAGE, DISK_REASON_MIRROR_ASIDE);
    rename_found(test, RENAME_SECOND, rename_in_use);
    check_named(test, RENAME_SECOND, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_NONE);
    rename_read(test, 0u, RENAME_SECOND, rename_in_use);
    check_named(test, RENAME_SECOND, RUN_DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS);
    rename_done(test);
}

static void t_a_folder_in_use_set_aside_waits_for_every_condition(ctest_t *test) {
    rename_open(test);
    rename_read(test, 0u, RENAME_FIRST, rename_in_use);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS);
    rename_found(test, RENAME_FIRST, rename_aside_now);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_NONE);
    rename_read(test, 0u, RENAME_FIRST, rename_aside_now);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_TOO_NEW);
    disk_bench_advance(RENAME_WEEK_S);
    rename_read(test, 0u, RENAME_FIRST, rename_aside_now);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE);
    rename_read(test, 0u, RENAME_SECOND, rename_in_use);
    run_begins(test);
    rename_read(test, 0u, RENAME_FIRST, rename_aside_now);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_RUN_PREPARING);
    run_is_over(test);
    rename_read(test, 0u, RENAME_FIRST, rename_aside_now);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_GARBAGE, DISK_REASON_MIRROR_ASIDE);
    rename_done(test);
}

static void t_a_folder_never_vouches_for_itself(ctest_t *test) {
    rename_open(test);
    disk_bench_advance(RENAME_WEEK_S);
    rename_read(test, 0u, RENAME_FIRST, rename_in_use);
    rename_read(test, 0u, RENAME_FIRST, rename_aside_old);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE);
    rename_done(test);
}

static void t_a_mirror_of_another_place_does_not_vouch(ctest_t *test) {
    rename_open(test);
    disk_bench_advance(RENAME_WEEK_S);
    rename_read(test, RENAME_OTHER_ROOT, RENAME_THIRD, rename_in_use);
    check_named(test, RENAME_THIRD, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_NONE);
    rename_read(test, 0u, RENAME_FIRST, rename_aside_old);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE);
    rename_read(test, 0u, RENAME_SECOND, rename_in_use);
    rename_read(test, 0u, RENAME_FIRST, rename_aside_old);
    check_named(test, RENAME_FIRST, RUN_DISK_LABEL_GARBAGE, DISK_REASON_MIRROR_ASIDE);
    rename_done(test);
}

CTEST_SUITE("run_disk_rename",
            {"a_garbage_folder_put_back_in_use_loses_the_label", t_a_garbage_folder_put_back_in_use_loses_the_label},
            {"a_folder_in_use_set_aside_waits_for_every_condition", t_a_folder_in_use_set_aside_waits_for_every_condition},
            {"a_folder_never_vouches_for_itself", t_a_folder_never_vouches_for_itself},
            {"a_mirror_of_another_place_does_not_vouch", t_a_mirror_of_another_place_does_not_vouch})
