#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_book/tests/disk_book_bench.h"

enum { REPLAY_STEPS = 2000u, REPLAY_ROOTS = 4u, REPLAY_FOLDERS = 16u };

static disk_book replay_first;
static disk_book replay_second;
static uint64_t replay_true_bytes[REPLAY_FOLDERS];
static uint64_t replay_rng_state;

static uint64_t replay_next_rand(void) {
    replay_rng_state ^= replay_rng_state << 13u;
    replay_rng_state ^= replay_rng_state >> 7u;
    replay_rng_state ^= replay_rng_state << 17u;
    return replay_rng_state;
}

static void replay_free_step(disk_book *book, uint64_t pick, int64_t now_us) {
    uint8_t root = (uint8_t)(pick % REPLAY_ROOTS);
    const char *paths[REPLAY_ROOTS] = {"/fake/p0", "/fake/p1", "/fake/p2", "/fake/p3"};
    run_disk_free rec;
    ev_bytes payload;
    ev_head head;
    (void)memset(&rec, 0, sizeof rec);
    rec.root = root;
    rec.floor = UINT64_C(20) * BENCH_GIB;
    rec.size = UINT64_C(500) * BENCH_GIB;
    rec.free = UINT64_C(50) * BENCH_GIB + (replay_next_rand() % (UINT64_C(200) * BENCH_GIB));
    rec.path_bytes = 8u;
    rec.state = RUN_DISK_STATE_WHOLE;
    rec.level = disk_book_level(&book->roots[root], rec.free, rec.state, now_us);
    payload = bench_pack_free(&rec, paths[root]);
    head = bench_head(now_us, payload.len);
    disk_book_on_free(book, &head, payload);
}

static void replay_size_step(disk_book *book, uint64_t pick, int64_t now_us, bool track_news) {
    uint64_t folder = (pick >> 8u) % REPLAY_FOLDERS;
    uint8_t root = (uint8_t)(folder % REPLAY_ROOTS);
    uint64_t bytes = (replay_next_rand() % UINT64_C(5000)) * BENCH_MIB;
    run_disk_size rec = bench_whole_size(folder + 1u, root, bytes, "folder");
    ev_bytes payload = bench_pack_size(&rec, "folder");
    ev_head head = bench_head(now_us, payload.len);
    if (!track_news) {
        disk_book_on_size(book, &head, payload);
        return;
    }
    replay_true_bytes[folder] = bytes;
    if (disk_book_news(disk_book_find(book, folder + 1u), &rec)) {
        disk_book_on_size(book, &head, payload);
    }
}

static void replay_same_step(disk_book *book, uint64_t pick, int64_t now_us) {
    uint64_t nums[2] = {((pick >> 4u) % REPLAY_FOLDERS) + 1u, ((pick >> 12u) % REPLAY_FOLDERS) + 1u};
    ev_bytes payload = bench_pack_same(nums, 2u);
    ev_head head = bench_head(now_us, payload.len);
    disk_book_on_same(book, &head, payload);
}

static void replay_run_step(disk_book *book, int64_t now_us, bool track_news) {
    uint64_t pick = replay_next_rand();
    uint32_t kind = (uint32_t)(pick % 10u);
    if (kind == 0u) {
        replay_free_step(book, pick, now_us);
    } else if (kind <= 7u) {
        replay_size_step(book, pick, now_us, track_news);
    } else {
        replay_same_step(book, pick, now_us);
    }
}

static bool replay_within_limit(uint64_t actual, uint64_t stored) {
    uint64_t diff = actual >= stored ? actual - stored : stored - actual;
    uint64_t larger = actual >= stored ? actual : stored;
    if (diff < UINT64_C(256) * BENCH_MIB) {
        return true;
    }
    return diff <= (UINT64_MAX / 20u) && diff * 20u < larger;
}

static void replay_two_thousand_identical(ctest_t *test) {
    uint32_t step;
    int64_t now_us = BENCH_EPOCH;
    disk_book_init(&replay_first);
    disk_book_init(&replay_second);
    bench_add_root(&replay_first, 0u, "/fake/p0", now_us);
    bench_add_root(&replay_first, 1u, "/fake/p1", now_us);
    bench_add_root(&replay_first, 2u, "/fake/p2", now_us);
    bench_add_root(&replay_first, 3u, "/fake/p3", now_us);
    bench_add_root(&replay_second, 0u, "/fake/p0", now_us);
    bench_add_root(&replay_second, 1u, "/fake/p1", now_us);
    bench_add_root(&replay_second, 2u, "/fake/p2", now_us);
    bench_add_root(&replay_second, 3u, "/fake/p3", now_us);
    replay_rng_state = UINT64_C(0x123456789abcdef);
    for (step = 0u; step < REPLAY_STEPS; step++) {
        replay_run_step(&replay_first, now_us + (int64_t)step * 43000000, false);
    }
    replay_rng_state = UINT64_C(0x123456789abcdef);
    for (step = 0u; step < REPLAY_STEPS; step++) {
        replay_run_step(&replay_second, now_us + (int64_t)step * 43000000, false);
    }
    CHECK_EQ_MEM(test, &replay_first, sizeof replay_first, &replay_second, sizeof replay_second);
}

static void replay_news_bounds_error(ctest_t *test) {
    uint32_t step;
    uint32_t idx;
    int64_t now_us = BENCH_EPOCH;
    disk_book_init(&replay_first);
    (void)memset(replay_true_bytes, 0, sizeof replay_true_bytes);
    for (idx = 0u; idx < REPLAY_ROOTS; idx++) {
        const char *paths[REPLAY_ROOTS] = {"/fake/p0", "/fake/p1", "/fake/p2", "/fake/p3"};
        bench_add_root(&replay_first, (uint8_t)idx, paths[idx], now_us);
    }
    replay_rng_state = UINT64_C(0xfedcba987654321);
    for (step = 0u; step < REPLAY_STEPS; step++) {
        replay_run_step(&replay_first, now_us + (int64_t)step * 43000000, true);
    }
    for (idx = 0u; idx < REPLAY_FOLDERS; idx++) {
        const disk_book_row *row = disk_book_find(&replay_first, idx + 1u);
        if (row != NULL) {
            CHECK(test, replay_within_limit(replay_true_bytes[idx], row->bytes));
        }
    }
}

static void replay_root_phase(disk_book *book, uint32_t phase, int64_t now_us) {
    const char *sets[3][2] = {
        {"/fake/set1a", "/fake/set1b"},
        {"/fake/set2a", "/fake/set2b"},
        {"/fake/set3a", "/fake/set3b"}
    };
    int64_t when = now_us + (int64_t)phase * 10000000;
    run_disk_size rec;
    ev_bytes payload;
    ev_head head;
    bench_add_root(book, 0u, sets[phase][0], when);
    bench_add_root(book, 1u, sets[phase][1], when + 10);
    rec = bench_whole_size(100u + phase, 0u, 1000u + phase, "item");
    payload = bench_pack_size(&rec, "item");
    head = bench_head(when + 20, payload.len);
    disk_book_on_size(book, &head, payload);
}

static void replay_setting_does_not_matter(ctest_t *test) {
    disk_book_init(&replay_first);
    replay_root_phase(&replay_first, 0u, BENCH_EPOCH);
    (void)memcpy(&replay_second, &replay_first, sizeof replay_second);
    replay_root_phase(&replay_first, 1u, BENCH_EPOCH);
    replay_root_phase(&replay_first, 2u, BENCH_EPOCH);
    replay_root_phase(&replay_second, 1u, BENCH_EPOCH);
    replay_root_phase(&replay_second, 2u, BENCH_EPOCH);
    CHECK_EQ_MEM(test, &replay_first, sizeof replay_first, &replay_second, sizeof replay_second);
}

CTEST_SUITE(
    "disk_book_replay",
    {"two_thousand_identical", replay_two_thousand_identical},
    {"news_bounds_error", replay_news_bounds_error},
    {"setting_does_not_matter", replay_setting_does_not_matter}
)
