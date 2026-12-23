#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"

enum { CASE_PLACE = 3, CASE_FOLDERS = 130, CASE_CHUNK = 32, CASE_BIG = 130, CASE_LATER_S = 72000, CASE_HOUR_S = 3600 };

static char case_chunk[DISK_BENCH_CHUNK_MAX];

static void check_done(ctest_t *test) {
    CHECK_EQ_U64(test, disk_bench_odd(), 0u);
    CHECK_EQ_I64(test, disk_bench_refold(), EVTEST_OK);
}

static void send_free(ctest_t *test, uint32_t index, uint64_t gib) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, case_chunk, sizeof case_chunk));
    CHECK(test, disk_bench_put_free(&buf, CASE_PLACE, gib * DISK_BENCH_GIB, "/srv/data"));
    CHECK_EQ_I64(test, disk_bench_output(disk_bench_step_id(), PROC_STREAM_STDOUT, index, core_buf_str(&buf)), EVTEST_OK);
}

static void send_sizes(ctest_t *test, uint32_t first, uint32_t last) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, case_chunk, sizeof case_chunk));
    for (uint32_t number = first; number <= last; number++) {
        uint64_t gib = number == CASE_BIG ? 112u : 1u;
        CHECK(test, disk_bench_put_size_at(&buf, CASE_PLACE, number, gib * DISK_BENCH_GIB));
    }
    CHECK_EQ_I64(test, disk_bench_output(disk_bench_step_id(), PROC_STREAM_STDOUT, first, core_buf_str(&buf)), EVTEST_OK);
}

static void all_read_once(ctest_t *test) {
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_tick(0u, 1u), EVTEST_OK);
    send_free(test, 0u, 100u);
    for (uint32_t first = 1u; first <= CASE_FOLDERS; first += CASE_CHUNK) {
        uint32_t last = first + CASE_CHUNK - 1u;
        send_sizes(test, first, last < CASE_FOLDERS ? last : CASE_FOLDERS);
    }
    CHECK_EQ_U64(test, disk_bench_state()->book.used, CASE_FOLDERS);
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 1u), EVTEST_OK);
}

static void quiet_look(ctest_t *test, uint32_t at_s) {
    core_str_t life = {0};
    core_str_t list = {0};
    disk_bench_advance(CASE_LATER_S);
    CHECK_EQ_I64(test, disk_bench_tick(0u, at_s), EVTEST_OK);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_STR(test, list.ptr, "none");
    CHECK_EQ_STR(test, life.ptr, "900");
}

static void check_big_record(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    run_disk_size record = {0};
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 1u);
    CHECK(test, disk_bench_nth_output(RUN_DISK_SIZE, 0u, &head, &payload));
    if (payload != NULL) memcpy(&record, payload, sizeof record);
    CHECK_EQ_U64(test, record.number, CASE_BIG);
    CHECK_EQ_U64(test, record.bytes, UINT64_C(124) * DISK_BENCH_GIB);
}

static void t_a_sudden_fall_is_explained_within_an_hour(ctest_t *test) {
    core_str_t life = {0};
    core_str_t list = {0};
    core_buf_t buf;
    int64_t fall_us;
    all_read_once(test);
    quiet_look(test, CASE_LATER_S);
    fall_us = disk_bench_now();
    disk_bench_advance(300u);
    send_free(test, 1u, 95u);
    disk_bench_advance(480u);
    send_free(test, 2u, 77u);
    disk_bench_advance(120u);
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_tick(0u, CASE_LATER_S + 1000u), EVTEST_OK);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_U64(test, disk_bench_items(list, "-now"), 8u);
    CHECK_EQ_U64(test, disk_bench_items(list, "3-0000000000000082-"), 1u);
    disk_bench_advance(1800u);
    CHECK(test, core_buf_init(&buf, case_chunk, sizeof case_chunk));
    CHECK(test, disk_bench_put_size_at(&buf, CASE_PLACE, CASE_BIG, UINT64_C(124) * DISK_BENCH_GIB));
    CHECK_EQ_I64(test, disk_bench_output(disk_bench_step_id(), PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    check_big_record(test);
    CHECK(test, disk_bench_now() - fall_us <= (int64_t)CASE_HOUR_S * DISK_BENCH_SEC_US);
    check_done(test);
}

CTEST_SUITE("run_disk_case",
            {"a_sudden_fall_is_explained_within_an_hour", t_a_sudden_fall_is_explained_within_an_hour})
