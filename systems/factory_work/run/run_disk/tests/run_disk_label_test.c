#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"

enum {
    LABEL_TEST_RUN_A = 42,
    LABEL_TEST_RUN_B = 43,
    LABEL_TEST_RUN_MISS = 999,
    LABEL_TEST_PULL = 7,
    LABEL_TEST_ISSUE = 12,
    LABEL_TEST_TASK = 5,
    LABEL_TEST_BYTES = 1000,
    LABEL_TEST_STEP_COUNT = 32,
    LABEL_TEST_DAY_S = 86400
};

static const int64_t LABEL_TEST_ASIDE_US = 1693000000000000;

static char label_chunk[DISK_BENCH_CHUNK_MAX];
static diskline label_aside;
static diskline label_mirror;
static diskline label_other;
static const char aside_mirror[] = "mirror.aside-20230901T000000Z";
static const char aside_gate[] = "gate-mirror.aside-20230901T000000Z";

typedef struct expected_size {
    uint64_t run_id;
    uint8_t label;
    uint8_t reason;
} expected_size;

static void finish_label_test(ctest_t *test) {
    CHECK_EQ_U64(test, disk_bench_odd(), 0u);
    CHECK_EQ_I64(test, disk_bench_refold(), EVTEST_OK);
}

static void fold_answered_start(ctest_t *test, uint64_t run_id) {
    run_answered event = {.run_id = run_id, .issue = LABEL_TEST_ISSUE, .verb = RUN_VERB_START,
                          .source = RUN_SOURCE_TOOL, .answer = RUN_ANSWER_TAKEN};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_ANSWERED, &event, sizeof event), EVTEST_OK);
}

static void fold_proc_started(ctest_t *test, uint64_t run_id) {
    proc_started event = {.starts = 1u, .run_id = run_id, .request_seq = 1u};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_PROC_STARTED, &event, sizeof event), EVTEST_OK);
}

static void fold_agent_ended(ctest_t *test, uint64_t run_id) {
    run_agent_ended event = {.run_id = run_id, .task_id = LABEL_TEST_TASK, .exit_code = 0,
                             .outcome = RUN_AGENT_SUCCESS, .cause = RUN_AGENT_CAUSE_EXIT};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_AGENT_ENDED, &event, sizeof event), EVTEST_OK);
}

static void fold_patch_ready(ctest_t *test, uint64_t run_id) {
    run_patch_ready event = {.run_id = run_id, .bytes = 100u, .files = 1u, .verdict = RUN_PATCH_GOOD};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_PATCH_READY, &event, sizeof event), EVTEST_OK);
}

static void fold_publish_wanted(ctest_t *test, uint64_t run_id) {
    run_publish_wanted event = {.run_id = run_id, .issue = LABEL_TEST_ISSUE, .patch_bytes = 100u};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_PUBLISH_WANTED, &event, sizeof event), EVTEST_OK);
}

static void fold_published(ctest_t *test, uint64_t run_id) {
    run_published event = {.run_id = run_id, .issue = LABEL_TEST_ISSUE, .pull = LABEL_TEST_PULL};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_PUBLISHED, &event, sizeof event), EVTEST_OK);
}

static void fold_pull_merged(ctest_t *test, uint64_t run_id) {
    run_pull_seen event = {.run_id = run_id, .pull = LABEL_TEST_PULL, .state = RUN_PULL_MERGED};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_PULL_SEEN, &event, sizeof event), EVTEST_OK);
}

static void fold_discard_wanted(ctest_t *test, uint64_t run_id) {
    run_discard_wanted event = {.run_id = run_id};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_DISCARD_WANTED, &event, sizeof event), EVTEST_OK);
}

static void fold_discarded(ctest_t *test, uint64_t run_id) {
    run_discarded event = {.run_id = run_id, .reason = 0u};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_DISCARDED, &event, sizeof event), EVTEST_OK);
}

static void fold_brief_failed(ctest_t *test, uint64_t run_id) {
    run_brief_failed event = {.run_id = run_id, .task_id = LABEL_TEST_TASK, .reason = 1u};
    CHECK_EQ_I64(test, disk_bench_fold(RUN_BRIEF_FAILED, &event, sizeof event), EVTEST_OK);
}

static void make_ready_run(ctest_t *test, uint64_t run_id) {
    fold_answered_start(test, run_id);
    fold_proc_started(test, run_id);
    fold_agent_ended(test, run_id);
    fold_patch_ready(test, run_id);
}

static void make_discarded_run(ctest_t *test, uint64_t run_id) {
    make_ready_run(test, run_id);
    fold_discard_wanted(test, run_id);
    fold_discarded(test, run_id);
}

static void make_phase_run(ctest_t *test, uint64_t run_id, uint8_t kind) {
    if (kind == 0u) {
        fold_answered_start(test, run_id);
    } else if (kind == 1u) {
        fold_answered_start(test, run_id);
        fold_proc_started(test, run_id);
    } else if (kind == 2u) {
        fold_answered_start(test, run_id);
        fold_proc_started(test, run_id);
        fold_agent_ended(test, run_id);
    } else if (kind == 3u) {
        make_ready_run(test, run_id);
        fold_publish_wanted(test, run_id);
    } else if (kind == 4u) {
        make_ready_run(test, run_id);
        fold_discard_wanted(test, run_id);
    }
}

static void make_done_run(ctest_t *test, uint64_t run_id, uint8_t kind) {
    if (kind == 5u) {
        make_ready_run(test, run_id);
    } else if (kind == 6u) {
        make_ready_run(test, run_id);
        fold_publish_wanted(test, run_id);
        fold_published(test, run_id);
    } else if (kind == 7u) {
        make_ready_run(test, run_id);
        fold_publish_wanted(test, run_id);
        fold_published(test, run_id);
        fold_pull_merged(test, run_id);
    } else if (kind == 8u) {
        fold_answered_start(test, run_id);
        fold_brief_failed(test, run_id);
    }
}

static bool put_reading(core_buf_t *buf, diskline *line, const char *name) {
    size_t len = strlen(name);
    if (len > DISKLINE_NAME_MAX) return false;
    if (len > 0u) memcpy(line->name, name, len);
    line->name_len = len & UINT8_MAX;
    line->kind = DISKLINE_SIZE;
    line->entries = 4u;
    line->took_ms = 100u;
    return diskline_write(buf, line);
}

static void open_with_roots(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    CHECK(test, disk_bench_next_look(1u));
    CHECK(test, core_buf_init(&buf, label_chunk, sizeof label_chunk));
    CHECK(test, disk_bench_put_free(&buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    CHECK(test, disk_bench_put_free(&buf, 1u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/runs"));
    CHECK(test, disk_bench_put_free(&buf, 2u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/caches"));
    CHECK(test, disk_bench_put_free(&buf, 3u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/other"));
    CHECK_EQ_I64(test, disk_bench_output(disk_bench_step_id(), PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
}

static void send_chunk(ctest_t *test, uint32_t index, core_buf_t *buf) {
    CHECK_EQ_I64(test, disk_bench_output(disk_bench_step_id(), PROC_STREAM_STDOUT, index, core_buf_str(buf)), EVTEST_OK);
}

static void send_reading(ctest_t *test, uint32_t index, diskline *line, const char *name) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, label_chunk, sizeof label_chunk));
    CHECK(test, put_reading(&buf, line, name));
    send_chunk(test, index, &buf);
}

static void send_found_root0(ctest_t *test, uint32_t index, uint64_t number, const char *name) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, label_chunk, sizeof label_chunk));
    CHECK(test, disk_bench_put_found(&buf, number, 0u, name));
    send_chunk(test, index, &buf);
}

static void read_size_rec(ctest_t *test, uint32_t nth, run_disk_size *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(out, 0, sizeof *out);
    CHECK(test, disk_bench_nth_output(RUN_DISK_SIZE, nth, &head, &payload));
    if (payload != NULL) memcpy(out, payload, sizeof *out);
}

static void check_size_nth(ctest_t *test, uint32_t nth, expected_size want) {
    run_disk_size rec;
    read_size_rec(test, nth, &rec);
    CHECK_EQ_U64(test, rec.run_id, want.run_id);
    CHECK_EQ_U64(test, rec.label, want.label);
    CHECK_EQ_U64(test, rec.reason, want.reason);
}

static void check_single_size(ctest_t *test, expected_size want) {
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 1u);
    check_size_nth(test, 0u, want);
}

static void check_same_one(ctest_t *test, uint64_t number) {
    ev_head head;
    const unsigned char *payload = NULL;
    run_disk_same same = {0};
    uint64_t seen = 0u;
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 0u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SAME), 1u);
    CHECK(test, disk_bench_nth_output(RUN_DISK_SAME, 0u, &head, &payload));
    if (payload != NULL) {
        memcpy(&same, payload, sizeof same);
        memcpy(&seen, payload + RUN_DISK_SAME_BYTES, sizeof seen);
    }
    CHECK_EQ_U64(test, same.records, 1u);
    CHECK_EQ_U64(test, seen, number);
}

static diskline make_line(uint8_t root, uint64_t number, uint64_t bytes, int64_t newest_us) {
    return (diskline){.root = root, .number = number, .bytes = bytes,
                      .newest_us = newest_us, .state = DISKLINE_STATE_WHOLE};
}

static void a_discarded_run_is_named_on_the_second_reading(ctest_t *test) {
    diskline line = make_line(1u, 10u, LABEL_TEST_BYTES, disk_bench_t0 + 10);
    open_with_roots(test);
    make_discarded_run(test, LABEL_TEST_RUN_A);
    line.newest_us = disk_bench_now();
    send_reading(test, 1u, &line, "42");
    check_single_size(test, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_UNKNOWN, DISK_REASON_CHANGED});
    send_reading(test, 2u, &line, "42");
    check_single_size(test, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_GARBAGE, DISK_REASON_DISCARDED});
    send_reading(test, 3u, &line, "42");
    check_same_one(test, 10u);
    finish_label_test(test);
}

static void a_folder_that_moved_again_is_not_named(ctest_t *test) {
    diskline line = make_line(1u, 10u, LABEL_TEST_BYTES, disk_bench_t0 + 10);
    open_with_roots(test);
    make_discarded_run(test, LABEL_TEST_RUN_A);
    line.newest_us = disk_bench_now();
    send_reading(test, 1u, &line, "42");
    send_reading(test, 2u, &line, "42");
    check_single_size(test, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_GARBAGE, DISK_REASON_DISCARDED});
    line.bytes = LABEL_TEST_BYTES + 1u;
    send_reading(test, 3u, &line, "42");
    check_single_size(test, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_UNKNOWN, DISK_REASON_CHANGED});
    finish_label_test(test);
}

static void check_run_phase(ctest_t *test, uint8_t kind, expected_size want) {
    diskline line = make_line(1u, 20u, LABEL_TEST_BYTES, disk_bench_t0 + 10);
    open_with_roots(test);
    if (kind < 5u) make_phase_run(test, LABEL_TEST_RUN_A, kind);
    else make_done_run(test, LABEL_TEST_RUN_A, kind);
    line.newest_us = disk_bench_now();
    send_reading(test, 1u, &line, "42");
    if (want.label == DISK_LABEL_GARBAGE) {
        check_single_size(test, (expected_size){want.run_id, DISK_LABEL_UNKNOWN, DISK_REASON_CHANGED});
        send_reading(test, 2u, &line, "42");
        check_single_size(test, want);
    } else {
        check_single_size(test, want);
        send_reading(test, 2u, &line, "42");
        check_same_one(test, line.number);
    }
    finish_label_test(test);
}

static void a_run_at_work_is_kept(ctest_t *test) {
    for (uint8_t kind = 0u; kind < 5u; kind++) {
        check_run_phase(test, kind, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_KEEP, DISK_REASON_AT_WORK});
    }
    check_run_phase(test, 5u, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_KEEP, DISK_REASON_NOT_PUBLISHED});
    check_run_phase(test, 6u, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_KEEP, DISK_REASON_PULL_NOT_MERGED});
    check_run_phase(test, 7u, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_GARBAGE, DISK_REASON_PULL_MERGED});
    check_run_phase(test, 8u, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_UNKNOWN, DISK_REASON_FAILED});
}

static void an_older_folder_with_the_number_of_a_run(ctest_t *test) {
    diskline line = make_line(1u, 10u, LABEL_TEST_BYTES, 0);
    open_with_roots(test);
    make_discarded_run(test, LABEL_TEST_RUN_A);
    line.newest_us = disk_bench_now() - 1;
    send_reading(test, 1u, &line, "42");
    check_single_size(test, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_UNKNOWN, DISK_REASON_OLDER_THAN_RUN});
    finish_label_test(test);
}

static void a_run_the_ledger_does_not_know(ctest_t *test) {
    diskline line = make_line(1u, 10u, LABEL_TEST_BYTES, disk_bench_t0);
    open_with_roots(test);
    send_reading(test, 1u, &line, "999");
    check_single_size(test, (expected_size){LABEL_TEST_RUN_MISS, DISK_LABEL_UNKNOWN, DISK_REASON_NO_LEDGER_ROW});
    finish_label_test(test);
}

static void check_place_run(ctest_t *test, uint8_t root, uint64_t num, expected_size want) {
    diskline line = make_line(root, num, LABEL_TEST_BYTES, disk_bench_now());
    send_reading(test, (uint32_t)(num * 2u), &line, "42");
    if (want.label == DISK_LABEL_GARBAGE) {
        check_single_size(test, (expected_size){want.run_id, DISK_LABEL_UNKNOWN, DISK_REASON_CHANGED});
        send_reading(test, (uint32_t)(num * 2u + 1u), &line, "42");
        check_single_size(test, want);
    } else {
        check_single_size(test, want);
        send_reading(test, (uint32_t)(num * 2u + 1u), &line, "42");
        check_same_one(test, line.number);
    }
}

static void the_same_name_in_another_place_is_no_run(ctest_t *test) {
    open_with_roots(test);
    make_discarded_run(test, LABEL_TEST_RUN_A);
    check_place_run(test, 3u, 10u, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_NONE});
    check_place_run(test, 1u, 11u, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_GARBAGE, DISK_REASON_DISCARDED});
    check_place_run(test, 2u, 12u, (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_GARBAGE, DISK_REASON_DISCARDED});
    finish_label_test(test);
}

static void check_mirror_cases_initial(ctest_t *test, diskline *aside) {
    label_mirror = make_line(0u, 1u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    open_with_roots(test);
    send_reading(test, 1u, aside, aside_mirror);
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE});
    send_reading(test, 2u, aside, aside_mirror);
    check_same_one(test, aside->number);
    send_found_root0(test, 3u, 1u, "mirror");
    label_other = make_line(0u, 11u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    send_reading(test, 4u, &label_other, aside_mirror);
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE});
    label_mirror.state = DISKLINE_STATE_TIME;
    send_reading(test, 5u, &label_mirror, "mirror");
    label_other.number = 12u;
    send_reading(test, 6u, &label_other, aside_mirror);
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE});
    label_mirror.state = DISKLINE_STATE_WHOLE;
    send_reading(test, 7u, &label_mirror, "mirror");
    send_reading(test, 8u, aside, aside_mirror);
    check_single_size(test, (expected_size){0u, DISK_LABEL_GARBAGE, DISK_REASON_MIRROR_ASIDE});
}

static void check_mirror_age_and_prep(ctest_t *test, diskline *aside) {
    const disk_book_row *mirror_row = disk_book_find(&disk_bench_state()->book, 1u);
    int64_t age_s;
    CHECK(test, mirror_row != NULL);
    age_s = (disk_bench_now() - mirror_row->read_us) / (int64_t)DISK_BENCH_SEC_US;
    disk_bench_advance((uint64_t)(LABEL_TEST_DAY_S - 1 - age_s));
    send_reading(test, 9u, aside, aside_mirror);
    check_same_one(test, aside->number);
    send_reading(test, 10u, aside, aside_mirror);
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE});
    label_mirror = make_line(0u, 1u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    send_reading(test, 11u, &label_mirror, "mirror");
    fold_answered_start(test, LABEL_TEST_RUN_B);
    send_reading(test, 12u, aside, aside_mirror);
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_RUN_PREPARING});
}

static void check_mirror_cross_vouch(ctest_t *test, diskline *aside) {
    label_other = make_line(0u, 2u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    open_with_roots(test);
    send_reading(test, 1u, &label_other, "gate-mirror");
    send_reading(test, 2u, aside, aside_mirror);
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE});
    finish_label_test(test);
    open_with_roots(test);
    label_mirror = make_line(0u, 4u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    label_other = make_line(0u, 3u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    send_reading(test, 1u, &label_mirror, "mirror");
    send_reading(test, 2u, &label_other, aside_gate);
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_MIRROR_NOT_WHOLE});
}

static void an_old_mirror_needs_the_new_one(ctest_t *test) {
    label_aside = make_line(0u, 10u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    check_mirror_cases_initial(test, &label_aside);
    check_mirror_age_and_prep(test, &label_aside);
    finish_label_test(test);
    check_mirror_cross_vouch(test, &label_aside);
    finish_label_test(test);
}

static void most_of_it_can_be_rebuilt(ctest_t *test) {
    diskline line = make_line(3u, 10u, 100u, disk_bench_t0);
    open_with_roots(test);
    line.rebuild = 95u;
    send_reading(test, 1u, &line, "build");
    check_single_size(test, (expected_size){0u, DISK_LABEL_REBUILD, DISK_REASON_REBUILDABLE});
    line.rebuild = 94u;
    send_reading(test, 2u, &line, "build");
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_NONE});
    line.rebuild = 95u;
    line.state = DISKLINE_STATE_TIME;
    send_reading(test, 3u, &line, "build");
    check_single_size(test, (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_NOT_WHOLE});
    finish_label_test(test);
}

static void the_factorys_own_folders_are_kept(ctest_t *test) {
    diskline mirror = make_line(0u, 10u, LABEL_TEST_BYTES, disk_bench_t0);
    diskline cache = make_line(0u, 11u, LABEL_TEST_BYTES, disk_bench_t0);
    open_with_roots(test);
    send_reading(test, 1u, &mirror, "mirror");
    check_single_size(test, (expected_size){0u, DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS});
    send_reading(test, 2u, &cache, "cache");
    check_single_size(test, (expected_size){0u, DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS});
    mirror.state = DISKLINE_STATE_TIME;
    mirror.number = 12u;
    cache.state = DISKLINE_STATE_TIME;
    cache.number = 13u;
    send_reading(test, 3u, &mirror, "mirror");
    check_single_size(test, (expected_size){0u, DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS});
    send_reading(test, 4u, &cache, "cache");
    check_single_size(test, (expected_size){0u, DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS});
    finish_label_test(test);
}

static void fill_step_head(ctest_t *test, core_buf_t *buf, expected_size *want) {
    diskline item;
    item = make_line(0u, 1u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    CHECK(test, put_reading(buf, &item, "mirror"));
    want[0] = (expected_size){0u, DISK_LABEL_KEEP, DISK_REASON_FACTORY_NEEDS};
    item = make_line(0u, 2u, LABEL_TEST_BYTES, LABEL_TEST_ASIDE_US);
    CHECK(test, put_reading(buf, &item, aside_mirror));
    want[1] = (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_CHANGED};
    CHECK(test, put_reading(buf, &item, aside_mirror));
    want[2] = (expected_size){0u, DISK_LABEL_GARBAGE, DISK_REASON_MIRROR_ASIDE};
    item = make_line(1u, 3u, LABEL_TEST_BYTES, disk_bench_now());
    CHECK(test, put_reading(buf, &item, "42"));
    want[3] = (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_UNKNOWN, DISK_REASON_CHANGED};
    CHECK(test, put_reading(buf, &item, "42"));
    want[4] = (expected_size){LABEL_TEST_RUN_A, DISK_LABEL_GARBAGE, DISK_REASON_DISCARDED};
    item = make_line(1u, 4u, LABEL_TEST_BYTES, disk_bench_now());
    CHECK(test, put_reading(buf, &item, "43"));
    want[5] = (expected_size){LABEL_TEST_RUN_B, DISK_LABEL_KEEP, DISK_REASON_NOT_PUBLISHED};
    item = make_line(1u, 5u, LABEL_TEST_BYTES, disk_bench_now());
    CHECK(test, put_reading(buf, &item, "999"));
    want[6] = (expected_size){LABEL_TEST_RUN_MISS, DISK_LABEL_UNKNOWN, DISK_REASON_NO_LEDGER_ROW};
}

static void fill_step_tail(ctest_t *test, core_buf_t *buf, expected_size *want) {
    for (uint32_t idx = 7u; idx < LABEL_TEST_STEP_COUNT; idx++) {
        bool rebuild = (idx % 2u) == 0u;
        diskline item = make_line(3u, 100u + idx, 100u, disk_bench_t0);
        item.rebuild = rebuild ? 95u : 10u;
        CHECK(test, put_reading(buf, &item, "item"));
        want[idx] = rebuild ? (expected_size){0u, DISK_LABEL_REBUILD, DISK_REASON_REBUILDABLE}
                            : (expected_size){0u, DISK_LABEL_UNKNOWN, DISK_REASON_NONE};
    }
}

static void the_labels_hold_a_whole_step(ctest_t *test) {
    static expected_size want[LABEL_TEST_STEP_COUNT];
    core_buf_t buf;
    open_with_roots(test);
    make_discarded_run(test, LABEL_TEST_RUN_A);
    make_ready_run(test, LABEL_TEST_RUN_B);
    CHECK(test, core_buf_init(&buf, label_chunk, sizeof label_chunk));
    fill_step_head(test, &buf, want);
    fill_step_tail(test, &buf, want);
    send_chunk(test, 1u, &buf);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), LABEL_TEST_STEP_COUNT);
    for (uint32_t idx = 0u; idx < LABEL_TEST_STEP_COUNT; idx++) {
        check_size_nth(test, idx, want[idx]);
    }
    finish_label_test(test);
}

CTEST_SUITE(
    "run_disk_label",
    {"a_discarded_run_is_named_on_the_second_reading", a_discarded_run_is_named_on_the_second_reading},
    {"a_folder_that_moved_again_is_not_named", a_folder_that_moved_again_is_not_named},
    {"a_run_at_work_is_kept", a_run_at_work_is_kept},
    {"an_older_folder_with_the_number_of_a_run", an_older_folder_with_the_number_of_a_run},
    {"a_run_the_ledger_does_not_know", a_run_the_ledger_does_not_know},
    {"the_same_name_in_another_place_is_no_run", the_same_name_in_another_place_is_no_run},
    {"an_old_mirror_needs_the_new_one", an_old_mirror_needs_the_new_one},
    {"most_of_it_can_be_rebuilt", most_of_it_can_be_rebuilt},
    {"the_factorys_own_folders_are_kept", the_factorys_own_folders_are_kept},
    {"the_labels_hold_a_whole_step", the_labels_hold_a_whole_step}
)
