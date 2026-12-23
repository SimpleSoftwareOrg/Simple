#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"

enum { TEST_TAIL_MAX = 1280, TEST_SECONDS_DAY = 86400 };

static unsigned char test_tail[TEST_TAIL_MAX];
static char chunk_buf[DISK_BENCH_CHUNK_MAX];

static void check_done(ctest_t *test) {
    CHECK_EQ_U64(test, disk_bench_odd(), 0u);
    CHECK_EQ_I64(test, disk_bench_refold(), EVTEST_OK);
}

static void run_day_ticks(ctest_t *test) {
    for (uint32_t hour = 0u; hour < 24u; hour++) {
        CHECK_EQ_I64(test, disk_bench_tick(3599u, (hour + 1u) * 3600u), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
        CHECK_EQ_U64(test, disk_bench_wakes(), 0u);
    }
}

static void t_watch_off_gives_no_records_or_wakes(ctest_t *test) {
    static const uint8_t off_values[] = {0u, 2u, 3u, 4u};
    CHECK(test, disk_bench_open());
    run_day_ticks(test);
    for (uint32_t idx = 0u; idx < sizeof off_values; idx++) {
        CHECK_EQ_I64(test, disk_bench_watch(off_values[idx]), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_state()->look.watch, off_values[idx]);
        CHECK_EQ_U64(test, disk_bench_wakes(), 0u);
        run_day_ticks(test);
    }
    CHECK_EQ_U64(test, disk_bench_state()->look.watch, 4u);
    check_done(test);
}

static void check_watch_args(ctest_t *test, const run_wanted *want, uint32_t tail_len, const char *list) {
    static const char prog[] = "factory-disk-watch";
    static const char cwd[] = "hooks";
    static const char sec[] = "0";
    uint32_t prog_len = (uint32_t)sizeof prog - 1u;
    uint32_t cwd_len = (uint32_t)sizeof cwd - 1u;
    uint32_t list_len = (uint32_t)strlen(list) + 1u;
    uint32_t expected_args = (uint32_t)sizeof sec + list_len;
    CHECK_EQ_U64(test, steps_field(want->run_id), STEPS_DISK);
    CHECK_EQ_U64(test, want->wall_limit_ms, 3900000u);
    CHECK_EQ_U64(test, want->stream_mask, 3u);
    CHECK_EQ_U64(test, want->arg_count, 2u);
    CHECK_EQ_U64(test, want->program_bytes, prog_len);
    CHECK_EQ_U64(test, want->cwd_bytes, cwd_len);
    CHECK_EQ_U64(test, want->args_bytes, expected_args);
    CHECK_EQ_MEM(test, test_tail, prog_len, prog, prog_len);
    CHECK_EQ_MEM(test, test_tail + prog_len, cwd_len, cwd, cwd_len);
    CHECK_EQ_MEM(test, test_tail + prog_len + cwd_len, sizeof sec, sec, sizeof sec);
    CHECK_EQ_MEM(test, test_tail + prog_len + cwd_len + sizeof sec, list_len, list, list_len);
    CHECK_EQ_U64(test, tail_len, prog_len + cwd_len + expected_args);
}

static void t_watch_one_asks_on_first_tick(ctest_t *test) {
    run_wanted want = {0};
    uint32_t tail_len = 0u;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, disk_bench_wakes(), 1u);
    CHECK_EQ_I64(test, disk_bench_tick(0u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, disk_bench_last_wanted(&want, test_tail, sizeof test_tail, &tail_len));
    check_watch_args(test, &want, tail_len, "none");
    check_done(test);
}

static void fill_found_root(ctest_t *test, uint64_t step_id) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, chunk_buf, sizeof chunk_buf));
    CHECK(test, disk_bench_put_free(&buf, 0u, UINT64_C(100) * DISK_BENCH_GIB, "/srv/work"));
    for (uint32_t idx = 0u; idx < 10u; idx++) {
        CHECK(test, disk_bench_put_found(&buf, (uint64_t)idx + 1u, 0u, "folder"));
    }
    CHECK(test, disk_bench_put_end(&buf, 0u, 10u));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
}

static void t_a_day_without_a_reading_forces_the_list(ctest_t *test) {
    core_str_t life = {0};
    core_str_t list = {0};
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_tick(0u, 1u), EVTEST_OK);
    fill_found_root(test, disk_bench_step_id());
    CHECK_EQ_I64(test, disk_bench_tick(0u, 2u), EVTEST_OK);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_U64(test, disk_bench_items(list, "0-"), 6u);
    CHECK_EQ_U64(test, disk_bench_items(list, "-now"), 0u);
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 0u), EVTEST_OK);
    disk_bench_advance(TEST_SECONDS_DAY);
    CHECK_EQ_I64(test, disk_bench_tick(0u, TEST_SECONDS_DAY + 10u), EVTEST_OK);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_U64(test, disk_bench_items(list, "-now"), 6u);
    check_done(test);
}

static void t_after_the_first_look_a_look_lasts(ctest_t *test) {
    core_str_t life = {0};
    core_str_t list = {0};
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_tick(0u, 1u), EVTEST_OK);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_STR(test, life.ptr, "0");
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_tick(0u, 2u), EVTEST_OK);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_STR(test, life.ptr, "900");
    CHECK_EQ_STR(test, list.ptr, "none");
    check_done(test);
}

static void t_replay_matches_live_state_byte_for_byte(ctest_t *test) {
    core_buf_t buf;
    uint64_t step_id;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_tick(0u, 1u), EVTEST_OK);
    step_id = disk_bench_step_id();
    CHECK(test, core_buf_init(&buf, chunk_buf, sizeof chunk_buf));
    CHECK(test, disk_bench_put_free(&buf, 0u, UINT64_C(80) * DISK_BENCH_GIB, "/srv/work"));
    CHECK(test, disk_bench_put_size(&buf, 11u, UINT64_C(2) * DISK_BENCH_GIB, "alpha"));
    CHECK(test, disk_bench_put_end(&buf, 0u, 1u));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_refold(), EVTEST_OK);
    check_done(test);
}

CTEST_SUITE("run_disk",
            {"watch_off_gives_no_records_or_wakes", t_watch_off_gives_no_records_or_wakes},
            {"watch_one_asks_on_first_tick", t_watch_one_asks_on_first_tick},
            {"a_day_without_a_reading_forces_the_list", t_a_day_without_a_reading_forces_the_list},
            {"after_the_first_look_a_look_lasts", t_after_the_first_look_a_look_lasts},
            {"replay_matches_live_state_byte_for_byte", t_replay_matches_live_state_byte_for_byte})
