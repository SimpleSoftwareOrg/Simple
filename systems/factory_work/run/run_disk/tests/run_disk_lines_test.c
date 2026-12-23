#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"

static char chunk_a[DISK_BENCH_CHUNK_MAX];
static char chunk_b[DISK_BENCH_CHUNK_MAX];

static void check_done(ctest_t *test) {
    CHECK_EQ_U64(test, disk_bench_odd(), 0u);
    CHECK_EQ_I64(test, disk_bench_refold(), EVTEST_OK);
}

static uint64_t open_look(ctest_t *test, uint32_t at_s) {
    CHECK_EQ_I64(test, disk_bench_tick(0u, at_s), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 1u);
    return disk_bench_step_id();
}

static void send_one_free(ctest_t *test, uint64_t step_id, uint8_t root, uint64_t free_bytes) {
    core_buf_t buf;
    const char *path = root == 0u ? "/srv/root0" : "/srv/root1";
    CHECK(test, core_buf_init(&buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(&buf, root, free_bytes, path));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
}

static void t_free_move_threshold(ctest_t *test) {
    uint64_t base = UINT64_C(100) * DISK_BENCH_GIB;
    uint64_t step_id;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    send_one_free(test, step_id, 0u, base);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 1u);
    CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
    step_id = open_look(test, 2u);
    send_one_free(test, step_id, 0u, base - (DISK_BENCH_GIB - 1u));
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 0u);
    send_one_free(test, step_id, 0u, base - DISK_BENCH_GIB);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 1u);
    CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
    check_done(test);
}

static void two_places(ctest_t *test, core_buf_t *buf, bool with_end, uint8_t last_root) {
    CHECK(test, core_buf_init(buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(buf, 0u, UINT64_C(100) * DISK_BENCH_GIB, "/srv/root0"));
    if (last_root > 0u) CHECK(test, disk_bench_put_free(buf, 1u, UINT64_C(100) * DISK_BENCH_GIB, "/srv/root1"));
    if (with_end) CHECK(test, disk_bench_put_end(buf, last_root, 0u));
}

static void look_at_places(ctest_t *test, uint32_t at_s, bool with_end, uint8_t last_root) {
    core_buf_t buf;
    uint64_t step_id = open_look(test, at_s);
    two_places(test, &buf, with_end, last_root);
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
}

static void t_a_place_past_the_last_one_is_gone(ctest_t *test) {
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    look_at_places(test, 1u, true, 1u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 2u);
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 1u), EVTEST_OK);
    look_at_places(test, 2u, true, 1u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 0u);
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 1u), EVTEST_OK);
    look_at_places(test, 3u, false, 0u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 0u);
    CHECK_EQ_U64(test, disk_bench_state()->book.roots[1].state, RUN_DISK_STATE_WHOLE);
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 1u), EVTEST_OK);
    look_at_places(test, 4u, true, 0u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 1u);
    CHECK_EQ_U64(test, disk_bench_state()->book.roots[0].state, RUN_DISK_STATE_WHOLE);
    CHECK_EQ_U64(test, disk_bench_state()->book.roots[1].state, RUN_DISK_STATE_GONE);
    CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 1u), EVTEST_OK);
    look_at_places(test, 5u, true, 0u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 0u);
    check_done(test);
}

static void t_found_dedups_and_tracks_name_change(ctest_t *test) {
    uint64_t step_id;
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    CHECK(test, core_buf_init(&buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(&buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    CHECK(test, disk_bench_put_found(&buf, 7u, 0u, "alpha"));
    CHECK(test, disk_bench_put_found(&buf, 7u, 0u, "alpha"));
    CHECK(test, disk_bench_put_found(&buf, 7u, 0u, "beta"));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 2u);
    check_done(test);
}

static void fill_257_chunk(ctest_t *test, core_buf_t *buf, uint32_t count) {
    CHECK(test, core_buf_init(buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    for (uint32_t idx = 0u; idx < count; idx++) {
        CHECK(test, disk_bench_put_found(buf, (uint64_t)idx + 1u, 0u, "item"));
    }
}

static void look_at_257(ctest_t *test, uint32_t at_s, const char *life_wanted, uint32_t records) {
    core_buf_t buf;
    core_str_t life = {0};
    core_str_t list = {0};
    uint64_t step_id = open_look(test, at_s);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_STR(test, life.ptr, life_wanted);
    fill_257_chunk(test, &buf, 257u);
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), records);
    CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
}

static void t_short_looks_learn_until_the_table_is_full(ctest_t *test) {
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    for (uint32_t idx = 0u; idx < 8u; idx++) look_at_257(test, idx + 1u, "0", 32u);
    CHECK_EQ_U64(test, disk_bench_state()->book.used, 256u);
    look_at_257(test, 9u, "900", 0u);
    check_done(test);
}

static void full_table(ctest_t *test) {
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    for (uint32_t idx = 0u; idx < 8u; idx++) look_at_257(test, idx + 1u, "0", 32u);
}

static void t_folders_without_a_row_do_not_count_as_new(ctest_t *test) {
    core_buf_t buf;
    core_str_t life = {0};
    core_str_t list = {0};
    full_table(test);
    for (uint32_t at_s = 9u; at_s < 12u; at_s++) {
        uint64_t step_id = open_look(test, at_s);
        CHECK(test, disk_bench_asked(&life, &list));
        CHECK_EQ_STR(test, life.ptr, "900");
        CHECK(test, disk_bench_items(list, "0-") > 0u);
        fill_257_chunk(test, &buf, 296u);
        CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 0u);
        CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
    }
    CHECK_EQ_U64(test, disk_bench_state()->book.used, 256u);
    check_done(test);
}

static void t_a_gone_folder_gives_its_row_to_a_new_one(ctest_t *test) {
    core_buf_t buf;
    uint64_t step_id;
    full_table(test);
    step_id = open_look(test, 9u);
    CHECK(test, core_buf_init(&buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_gone(&buf, 0u, 5u));
    CHECK(test, disk_bench_put_found(&buf, 300u, 0u, "late"));
    CHECK(test, disk_bench_put_found(&buf, 301u, 0u, "later"));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 2u);
    CHECK_EQ_U64(test, disk_bench_state()->book.used, 256u);
    CHECK(test, disk_book_find(&disk_bench_state()->book, 5u) == NULL);
    CHECK(test, disk_book_find(&disk_bench_state()->book, 300u) != NULL);
    CHECK(test, disk_book_find(&disk_bench_state()->book, 301u) == NULL);
    check_done(test);
}

static void put_40_others(ctest_t *test, core_buf_t *buf, uint32_t round) {
    CHECK(test, core_buf_init(buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    if (round == 1u) CHECK(test, disk_bench_put_size(buf, 7u, DISK_BENCH_GIB, "stays"));
    for (uint32_t idx = 0u; round > 1u && idx < 32u; idx++) {
        CHECK(test, disk_bench_put_gone(buf, 0u, ((uint64_t)round - 1u) * 1000u + idx));
    }
    for (uint32_t idx = 0u; idx < 40u; idx++) {
        CHECK(test, disk_bench_put_found(buf, (uint64_t)round * 1000u + idx, 0u, "short"));
    }
}

static void look_at_40_others(ctest_t *test, uint32_t round, const char *life_wanted) {
    core_buf_t buf;
    core_str_t life = {0};
    core_str_t list = {0};
    uint64_t step_id = open_look(test, round);
    CHECK(test, disk_bench_asked(&life, &list));
    CHECK_EQ_STR(test, life.ptr, life_wanted);
    CHECK_EQ_U64(test, disk_bench_items(list, "0-0000000000000007-"), life_wanted[0] == '9' ? 1u : 0u);
    put_40_others(test, &buf, round);
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_state()->look.found, 32u);
    CHECK_EQ_U64(test, disk_bench_state()->book.used, 33u);
    CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
}

static void t_other_folders_in_every_look_do_not_stop_the_reading(ctest_t *test) {
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    for (uint32_t round = 1u; round <= 8u; round++) look_at_40_others(test, round, "0");
    disk_bench_advance(3700u);
    look_at_40_others(test, 9u, "900");
    for (uint32_t round = 10u; round <= 17u; round++) look_at_40_others(test, round, "0");
    look_at_40_others(test, 18u, "900");
    check_done(test);
}

static void sizes_from(ctest_t *test, core_buf_t *buf, uint32_t first, uint32_t count) {
    CHECK(test, core_buf_init(buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    for (uint32_t idx = 0u; idx < count; idx++) {
        CHECK(test, disk_bench_put_size(buf, (uint64_t)first + idx, DISK_BENCH_GIB, "dir"));
    }
}

static void check_same_count(ctest_t *test, uint32_t expected) {
    ev_head head;
    const unsigned char *payload = NULL;
    run_disk_same same = {0};
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SAME), 1u);
    CHECK(test, disk_bench_nth_output(RUN_DISK_SAME, 0u, &head, &payload));
    if (payload != NULL) memcpy(&same, payload, sizeof same);
    CHECK_EQ_U64(test, same.records, expected);
}

static void t_a_step_takes_thirty_two_answers(ctest_t *test) {
    uint64_t step_id;
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    sizes_from(test, &buf, 1u, 33u);
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 32u);
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 1u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 0u);
    check_same_count(test, 32u);
    sizes_from(test, &buf, 33u, 1u);
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 2u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 1u);
    check_done(test);
}

static void t_the_fullest_step_fits(ctest_t *test) {
    static const char name[] = "aaaaaaaaaabbbbbbbbbbccccccccccddddddddddeeeeeeee";
    uint64_t step_id;
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    CHECK(test, core_buf_init(&buf, chunk_a, sizeof chunk_a));
    for (uint8_t root = 0u; root < 8u; root++) {
        char path[] = "/srv/a";
        path[5] = (char)('a' + root);
        CHECK(test, disk_bench_put_free(&buf, root, UINT64_C(50) * DISK_BENCH_GIB, path));
    }
    for (uint32_t idx = 0u; idx < 40u; idx++) CHECK(test, disk_bench_put_found(&buf, 100u + idx, 0u, name));
    for (uint32_t idx = 0u; idx < 40u; idx++) CHECK(test, disk_bench_put_size(&buf, 200u + idx, DISK_BENCH_GIB, name));
    CHECK(test, disk_bench_put_end(&buf, 0u, 80u));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 15u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 64u);
    check_done(test);
}

static void t_a_folder_that_is_gone_leaves_the_table(ctest_t *test) {
    uint64_t step_id;
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    sizes_from(test, &buf, 5u, 1u);
    CHECK(test, disk_bench_put_gone(&buf, 0u, 5u));
    CHECK(test, disk_bench_put_gone(&buf, 0u, 5u));
    CHECK(test, disk_bench_put_gone(&buf, 0u, 6u));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 2u);
    CHECK_EQ_U64(test, disk_bench_state()->book.used, 0u);
    check_done(test);
}

static void t_a_folder_of_an_unknown_place_is_skipped(ctest_t *test) {
    uint64_t step_id;
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    CHECK(test, core_buf_init(&buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_found(&buf, 5u, 0u, "early"));
    CHECK(test, disk_bench_put_size(&buf, 6u, DISK_BENCH_GIB, "early"));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 0u);
    check_done(test);
}

static void t_partial_line_odd_bytes_and_second_chunk(ctest_t *test) {
    uint64_t step_id;
    core_buf_t buf;
    core_str_t whole;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    CHECK(test, core_buf_init(&buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(&buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    core_buf_put_str(&buf, core_str_from_cstr("dk1 X \xff\xfe bad .\n"));
    CHECK(test, disk_bench_put_found(&buf, 9u, 0u, "good"));
    whole = core_buf_str(&buf);
    whole.len -= 1u;
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 0u, whole), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 1u);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 0u);
    CHECK(test, core_buf_init(&buf, chunk_b, sizeof chunk_b));
    CHECK(test, disk_bench_put_found(&buf, 9u, 0u, "good"));
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDOUT, 1u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_SIZE), 1u);
    check_done(test);
}

static void t_other_run_and_stderr_change_nothing(ctest_t *test) {
    uint64_t step_id;
    core_buf_t buf;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = open_look(test, 1u);
    CHECK(test, core_buf_init(&buf, chunk_a, sizeof chunk_a));
    CHECK(test, disk_bench_put_free(&buf, 0u, UINT64_C(50) * DISK_BENCH_GIB, "/srv/work"));
    CHECK_EQ_I64(test, disk_bench_output(step_id + 1u, PROC_STREAM_STDOUT, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 0u);
    CHECK_EQ_I64(test, disk_bench_output(step_id, PROC_STREAM_STDERR, 0u, core_buf_str(&buf)), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_DISK_FREE), 0u);
    check_done(test);
}

CTEST_SUITE("run_disk_lines",
            {"free_move_threshold", t_free_move_threshold},
            {"a_place_past_the_last_one_is_gone", t_a_place_past_the_last_one_is_gone},
            {"found_dedups_and_tracks_name_change", t_found_dedups_and_tracks_name_change},
            {"short_looks_learn_until_the_table_is_full", t_short_looks_learn_until_the_table_is_full},
            {"folders_without_a_row_do_not_count_as_new", t_folders_without_a_row_do_not_count_as_new},
            {"a_gone_folder_gives_its_row_to_a_new_one", t_a_gone_folder_gives_its_row_to_a_new_one},
            {"other_folders_in_every_look_do_not_stop_the_reading", t_other_folders_in_every_look_do_not_stop_the_reading},
            {"a_step_takes_thirty_two_answers", t_a_step_takes_thirty_two_answers},
            {"the_fullest_step_fits", t_the_fullest_step_fits},
            {"a_folder_that_is_gone_leaves_the_table", t_a_folder_that_is_gone_leaves_the_table},
            {"a_folder_of_an_unknown_place_is_skipped", t_a_folder_of_an_unknown_place_is_skipped},
            {"partial_line_odd_bytes_and_second_chunk", t_partial_line_odd_bytes_and_second_chunk},
            {"other_run_and_stderr_change_nothing", t_other_run_and_stderr_change_nothing})
