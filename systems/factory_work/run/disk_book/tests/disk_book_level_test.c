#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_book/tests/disk_book_bench.h"

static disk_book_root make_root(uint64_t floor, uint64_t mark_free, int64_t mark_us, uint8_t level) {
    disk_book_root root;
    (void)memset(&root, 0, sizeof root);
    root.floor = floor;
    root.mark_free = mark_free;
    root.mark_us = mark_us;
    root.next_free = mark_free;
    root.next_us = mark_us;
    root.path_bytes = 10u;
    (void)memcpy(root.path, "/fake/root", 10u);
    root.state = RUN_DISK_STATE_WHOLE;
    root.level = level;
    return root;
}

static void level_floor_zero_and_unreadable(ctest_t *test) {
    disk_book_root zero_root = make_root(0u, 0u, BENCH_EPOCH, RUN_DISK_BELOW);
    disk_book_root read_root = make_root(UINT64_C(20) * BENCH_GIB, UINT64_C(40) * BENCH_GIB, BENCH_EPOCH, RUN_DISK_WARNING);
    CHECK_EQ_U64(test, disk_book_level(&zero_root, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH), RUN_DISK_ENOUGH);
    CHECK_EQ_U64(test, disk_book_level(&zero_root, 0u, RUN_DISK_STATE_UNREADABLE, BENCH_EPOCH), RUN_DISK_ENOUGH);
    CHECK_EQ_U64(test, disk_book_level(&read_root, 0u, RUN_DISK_STATE_UNREADABLE, BENCH_EPOCH), RUN_DISK_WARNING);
    read_root.level = RUN_DISK_BELOW;
    CHECK_EQ_U64(test, disk_book_level(&read_root, UINT64_C(100) * BENCH_GIB, RUN_DISK_STATE_UNREADABLE, BENCH_EPOCH), RUN_DISK_BELOW);
}

static void level_fall_59_60_61_and_9_min(ctest_t *test) {
    uint64_t floor = UINT64_C(100) * BENCH_GIB;
    disk_book_root root = make_root(floor, floor + UINT64_C(119) * BENCH_GIB, BENCH_EPOCH, RUN_DISK_ENOUGH);
    uint64_t left = 0u;
    int64_t now = BENCH_EPOCH + (int64_t)(UINT64_C(60) * BENCH_MIN_US);
    CHECK(test, disk_book_left_s(&root, floor + UINT64_C(59) * BENCH_GIB, now, &left));
    CHECK_EQ_U64(test, left, 59u * 60u);
    CHECK_EQ_U64(test, disk_book_level(&root, floor + UINT64_C(59) * BENCH_GIB, RUN_DISK_STATE_WHOLE, now), RUN_DISK_WARNING);
    root.mark_free = floor + UINT64_C(120) * BENCH_GIB;
    CHECK(test, disk_book_left_s(&root, floor + UINT64_C(60) * BENCH_GIB, now, &left));
    CHECK_EQ_U64(test, left, 60u * 60u);
    CHECK_EQ_U64(test, disk_book_level(&root, floor + UINT64_C(60) * BENCH_GIB, RUN_DISK_STATE_WHOLE, now), RUN_DISK_WARNING);
    root.mark_free = floor + UINT64_C(121) * BENCH_GIB;
    CHECK(test, disk_book_left_s(&root, floor + UINT64_C(61) * BENCH_GIB, now, &left));
    CHECK_EQ_U64(test, left, 61u * 60u);
    CHECK_EQ_U64(test, disk_book_level(&root, floor + UINT64_C(61) * BENCH_GIB, RUN_DISK_STATE_WHOLE, now), RUN_DISK_ENOUGH);
    root.mark_free = floor + UINT64_C(40) * BENCH_GIB;
    now = BENCH_EPOCH + (int64_t)(UINT64_C(9) * BENCH_MIN_US);
    CHECK(test, !disk_book_left_s(&root, floor + UINT64_C(30) * BENCH_GIB, now, &left));
    CHECK_EQ_U64(test, disk_book_level(&root, floor + UINT64_C(30) * BENCH_GIB, RUN_DISK_STATE_WHOLE, now), RUN_DISK_ENOUGH);
}

static void level_way_back_border(ctest_t *test) {
    uint64_t floor = UINT64_C(100) * BENCH_GIB;
    uint64_t warn = floor + floor / 4u;
    uint64_t clear = warn + BENCH_GIB;
    disk_book_root root = make_root(floor, clear, BENCH_EPOCH, RUN_DISK_WARNING);
    int64_t now = BENCH_EPOCH + (int64_t)(UINT64_C(60) * BENCH_MIN_US);
    CHECK_EQ_U64(test, disk_book_level(&root, clear - 1u, RUN_DISK_STATE_WHOLE, now), RUN_DISK_WARNING);
    CHECK_EQ_U64(test, disk_book_level(&root, clear, RUN_DISK_STATE_WHOLE, now), RUN_DISK_ENOUGH);
    root.level = RUN_DISK_BELOW;
    CHECK_EQ_U64(test, disk_book_level(&root, clear - 1u, RUN_DISK_STATE_WHOLE, now), RUN_DISK_WARNING);
    CHECK_EQ_U64(test, disk_book_level(&root, clear, RUN_DISK_STATE_WHOLE, now), RUN_DISK_ENOUGH);
    root.level = RUN_DISK_WARNING;
    root.mark_free = floor + UINT64_C(135) * BENCH_GIB;
    CHECK_EQ_U64(test, disk_book_level(&root, floor + UINT64_C(75) * BENCH_GIB, RUN_DISK_STATE_WHOLE, now), RUN_DISK_WARNING);
    root.mark_free = floor + UINT64_C(151) * BENCH_GIB;
    CHECK_EQ_U64(test, disk_book_level(&root, floor + UINT64_C(91) * BENCH_GIB, RUN_DISK_STATE_WHOLE, now), RUN_DISK_ENOUGH);
}

static uint32_t run_swing(uint64_t floor, uint64_t low_val, uint64_t high_val) {
    static disk_book book;
    uint32_t records = 0u;
    uint32_t step;
    int64_t now = BENCH_EPOCH;
    run_disk_free rec;
    core_str_t path = {.ptr = "/fake/swing", .len = 11u};
    disk_book_init(&book);
    (void)memset(&rec, 0, sizeof rec);
    rec.floor = floor;
    rec.size = UINT64_C(500) * BENCH_GIB;
    rec.path_bytes = 11u;
    rec.state = RUN_DISK_STATE_WHOLE;
    rec.free = high_val + BENCH_GIB;
    rec.level = RUN_DISK_ENOUGH;
    disk_book_on_free(&book, &(ev_head){.len = RUN_DISK_FREE_BYTES + 11u, .time_us = now}, bench_pack_free(&rec, path.ptr));
    for (step = 0u; step < 60u; step++) {
        uint64_t cur = (step % 2u) == 0u ? low_val : high_val;
        now += (int64_t)BENCH_MIN_US;
        rec.free = cur;
        rec.level = disk_book_level(&book.roots[0], cur, RUN_DISK_STATE_WHOLE, now);
        if (disk_book_free_news(&book.roots[0], &rec, path)) {
            records++;
            disk_book_on_free(&book, &(ev_head){.len = RUN_DISK_FREE_BYTES + 11u, .time_us = now}, bench_pack_free(&rec, path.ptr));
        }
    }
    return records;
}

static void level_no_flapping_borders(ctest_t *test) {
    uint64_t floor = UINT64_C(100) * BENCH_GIB;
    uint64_t warn = floor + floor / 4u;
    uint64_t half = UINT64_C(45) * BENCH_GIB / 100u;
    uint32_t warn_recs = run_swing(floor, warn - half, warn + half);
    uint32_t floor_recs = run_swing(floor, floor - half, floor + half);
    CHECK(test, warn_recs <= 1u);
    CHECK(test, floor_recs <= 1u);
}

static uint8_t fall_look(disk_book *book, uint64_t free_gib, int64_t now) {
    core_str_t path = {.ptr = "/fake/fall", .len = 10u};
    run_disk_free rec;
    (void)memset(&rec, 0, sizeof rec);
    rec.free = free_gib * BENCH_GIB;
    rec.size = UINT64_C(500) * BENCH_GIB;
    rec.floor = UINT64_C(72) * BENCH_GIB;
    rec.path_bytes = 10u;
    rec.level = disk_book_level(&book->roots[0], rec.free, RUN_DISK_STATE_WHOLE, now);
    if (disk_book_free_news(&book->roots[0], &rec, path)) {
        disk_book_on_free(book, &(ev_head){.len = RUN_DISK_FREE_BYTES + 10u, .time_us = now}, bench_pack_free(&rec, path.ptr));
    }
    return rec.level;
}

static void level_fall_after_ten_quiet_hours(ctest_t *test) {
    static disk_book book;
    int64_t start = BENCH_EPOCH + (int64_t)(UINT64_C(10) * BENCH_HOUR_US);
    uint64_t minute = 0u;
    uint64_t expected = 1u;
    uint8_t level = RUN_DISK_ENOUGH;
    disk_book_init(&book);
    CHECK_EQ_U64(test, fall_look(&book, 167u, BENCH_EPOCH), RUN_DISK_ENOUGH);
    CHECK_EQ_U64(test, fall_look(&book, 167u, start), RUN_DISK_ENOUGH);
    while (level == RUN_DISK_ENOUGH && minute < 19u) {
        minute++;
        level = fall_look(&book, 167u - 5u * minute, start + (int64_t)(minute * BENCH_MIN_US));
    }
    while ((167u - 5u * expected - 72u) * (expected + 29u) > 5u * expected * 60u) {
        expected++;
    }
    CHECK_EQ_U64(test, level, RUN_DISK_WARNING);
    CHECK_EQ_U64(test, minute, expected);
    CHECK_EQ_U64(test, minute, 8u);
}

static void level_backwards_and_uint64_max(ctest_t *test) {
    uint64_t top = UINT64_MAX;
    disk_book_root root = make_root(top - 10u, top, BENCH_EPOCH, RUN_DISK_ENOUGH);
    uint64_t left = 0u;
    CHECK(test, !disk_book_left_s(&root, top - 5u, BENCH_EPOCH - 1000, &left));
    CHECK_EQ_U64(test, disk_book_level(&root, top - 5u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH - 1000), RUN_DISK_WARNING);
    CHECK_EQ_U64(test, disk_book_level(&root, top - 11u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH), RUN_DISK_BELOW);
    root.floor = UINT64_C(100);
    root.mark_free = top;
    root.mark_us = 0;
    CHECK(test, disk_book_left_s(&root, top - 1u, INT64_MAX, &left));
    CHECK_EQ_U64(test, left, UINT64_MAX);
}

CTEST_SUITE(
    "disk_book_level",
    {"floor_zero_and_unreadable", level_floor_zero_and_unreadable},
    {"fall_59_60_61_and_9_min", level_fall_59_60_61_and_9_min},
    {"way_back_border", level_way_back_border},
    {"no_flapping_borders", level_no_flapping_borders},
    {"fall_after_ten_quiet_hours", level_fall_after_ten_quiet_hours},
    {"backwards_and_uint64_max", level_backwards_and_uint64_max}
)
