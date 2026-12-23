#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_book/tests/disk_book_bench.h"

static disk_book_row make_row(uint64_t bytes, uint8_t state, uint8_t label, uint8_t reason) {
    disk_book_row row;
    (void)memset(&row, 0, sizeof row);
    row.number = 42u;
    row.bytes = bytes;
    row.newest_us = BENCH_EPOCH;
    row.read_us = BENCH_EPOCH;
    row.root = 1u;
    row.state = state;
    row.label = label;
    row.reason = reason;
    row.used = 1u;
    return row;
}

static run_disk_size make_next(uint64_t bytes, uint8_t state, uint8_t label, uint8_t reason) {
    run_disk_size next;
    (void)memset(&next, 0, sizeof next);
    next.number = 42u;
    next.bytes = bytes;
    next.newest_us = BENCH_EPOCH;
    next.root = 1u;
    next.state = state;
    next.label = label;
    next.reason = reason;
    return next;
}

static void news_percent_and_bytes(ctest_t *test) {
    uint64_t ten_gib = UINT64_C(10) * BENCH_GIB;
    uint64_t exact_5_up = ten_gib + UINT64_C(565127276);
    uint64_t just_under_5_up = ten_gib + UINT64_C(565127275);
    uint64_t exact_5_down = ten_gib - (ten_gib / 20u);
    uint64_t just_under_5_down = exact_5_down + 1u;
    disk_book_row row = make_row(ten_gib, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 0u);
    run_disk_size next = make_next(just_under_5_up, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 0u);
    CHECK(test, !disk_book_news(&row, &next));
    next.bytes = exact_5_up;
    CHECK(test, disk_book_news(&row, &next));
    next.bytes = exact_5_up + 1u;
    CHECK(test, disk_book_news(&row, &next));
    next.bytes = just_under_5_down;
    CHECK(test, !disk_book_news(&row, &next));
    next.bytes = exact_5_down;
    CHECK(test, disk_book_news(&row, &next));
}

static void news_49_percent_and_256_mib(ctest_t *test) {
    uint64_t base_ten = UINT64_C(10000) * BENCH_MIB;
    uint64_t small_base = UINT64_C(1000) * BENCH_MIB;
    disk_book_row row = make_row(base_ten, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 0u);
    run_disk_size next = make_next(base_ten + UINT64_C(515) * BENCH_MIB, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 0u);
    CHECK(test, !disk_book_news(&row, &next));
    next.bytes = base_ten - UINT64_C(490) * BENCH_MIB;
    CHECK(test, !disk_book_news(&row, &next));
    row.bytes = UINT64_C(4000) * BENCH_MIB;
    next.bytes = row.bytes + UINT64_C(255) * BENCH_MIB;
    CHECK(test, !disk_book_news(&row, &next));
    next.bytes = row.bytes + UINT64_C(256) * BENCH_MIB;
    CHECK(test, disk_book_news(&row, &next));
    next.bytes = row.bytes - UINT64_C(255) * BENCH_MIB;
    CHECK(test, !disk_book_news(&row, &next));
    next.bytes = row.bytes - UINT64_C(256) * BENCH_MIB;
    CHECK(test, disk_book_news(&row, &next));
    row.bytes = small_base;
    next.bytes = small_base + UINT64_C(200) * BENCH_MIB;
    CHECK(test, !disk_book_news(&row, &next));
    next.bytes = small_base + UINT64_C(256) * BENCH_MIB;
    CHECK(test, disk_book_news(&row, &next));
}

static void news_fields_and_first_read(ctest_t *test) {
    uint64_t base = UINT64_C(10) * BENCH_GIB;
    disk_book_row row = make_row(base, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 1u);
    run_disk_size next = make_next(base, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 1u);
    CHECK(test, disk_book_news(NULL, &next));
    row.read_us = 0;
    CHECK(test, disk_book_news(&row, &next));
    row.read_us = BENCH_EPOCH;
    CHECK(test, !disk_book_news(&row, &next));
    next.label = RUN_DISK_LABEL_KEEP;
    CHECK(test, disk_book_news(&row, &next));
    next.label = RUN_DISK_LABEL_UNKNOWN;
    next.reason = 2u;
    CHECK(test, disk_book_news(&row, &next));
    next.reason = 1u;
    next.run_id = 9u;
    CHECK(test, disk_book_news(&row, &next));
    next.run_id = 0u;
    next.root = 2u;
    CHECK(test, disk_book_news(&row, &next));
}

static void news_least_and_whole_rules(ctest_t *test) {
    uint64_t base = UINT64_C(10) * BENCH_GIB;
    disk_book_row least_row = make_row(base, RUN_DISK_STATE_TIME, RUN_DISK_LABEL_UNKNOWN, 0u);
    run_disk_size next = make_next(base - BENCH_GIB, RUN_DISK_STATE_TIME, RUN_DISK_LABEL_UNKNOWN, 0u);
    CHECK(test, !disk_book_news(&least_row, &next));
    next.bytes = base;
    CHECK(test, !disk_book_news(&least_row, &next));
    next.bytes = base + BENCH_GIB;
    CHECK(test, disk_book_news(&least_row, &next));
    next.bytes = base - BENCH_GIB;
    next.state = RUN_DISK_STATE_DEPTH;
    CHECK(test, !disk_book_news(&least_row, &next));
    next.bytes = base;
    CHECK(test, !disk_book_news(&least_row, &next));
    next.bytes = base + BENCH_GIB;
    CHECK(test, disk_book_news(&least_row, &next));
    next.bytes = base;
    next.state = RUN_DISK_STATE_WHOLE;
    CHECK(test, disk_book_news(&least_row, &next));
    least_row.state = RUN_DISK_STATE_WHOLE;
    next.state = RUN_DISK_STATE_UNREADABLE;
    CHECK(test, disk_book_news(&least_row, &next));
}

static void news_near_uint64_max(ctest_t *test) {
    uint64_t top = UINT64_MAX;
    uint64_t exact_diff = UINT64_C(922337203685477581);
    disk_book_row row = make_row(top, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 0u);
    run_disk_size next = make_next(top - (exact_diff - 1u), RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 0u);
    CHECK(test, !disk_book_news(&row, &next));
    next.bytes = top - exact_diff;
    CHECK(test, disk_book_news(&row, &next));
    row.bytes = top - exact_diff;
    next.bytes = top;
    CHECK(test, disk_book_news(&row, &next));
    row.bytes = top - (exact_diff - 1u);
    CHECK(test, !disk_book_news(&row, &next));
}

static void news_changed_and_free(ctest_t *test) {
    disk_book_row row = make_row(100u, RUN_DISK_STATE_WHOLE, RUN_DISK_LABEL_UNKNOWN, 0u);
    static disk_book_root root;
    run_disk_free free_rec;
    core_str_t path = {.ptr = "/fake/alpha", .len = 11u};
    core_str_t other = {.ptr = "/fake/beta", .len = 10u};
    CHECK_EQ_U64(test, disk_book_changed(NULL, 100u, BENCH_EPOCH), 1u);
    CHECK_EQ_U64(test, disk_book_changed(&row, 100u, BENCH_EPOCH), 0u);
    CHECK_EQ_U64(test, disk_book_changed(&row, 101u, BENCH_EPOCH), 1u);
    CHECK_EQ_U64(test, disk_book_changed(&row, 100u, BENCH_EPOCH + 1), 1u);
    row.read_us = 0;
    CHECK_EQ_U64(test, disk_book_changed(&row, 100u, BENCH_EPOCH), 1u);
    (void)memset(&root, 0, sizeof root);
    (void)memset(&free_rec, 0, sizeof free_rec);
    free_rec.free = UINT64_C(50) * BENCH_GIB;
    CHECK(test, disk_book_free_news(&root, &free_rec, path));
    root.path_bytes = 11u;
    (void)memcpy(root.path, path.ptr, path.len);
    root.free = free_rec.free;
    CHECK(test, !disk_book_free_news(&root, &free_rec, path));
    CHECK(test, disk_book_free_news(&root, &free_rec, other));
    free_rec.free = root.free + BENCH_GIB - 1u;
    CHECK(test, !disk_book_free_news(&root, &free_rec, path));
    free_rec.free = root.free + BENCH_GIB;
    CHECK(test, disk_book_free_news(&root, &free_rec, path));
}

CTEST_SUITE(
    "disk_book_news",
    {"percent_and_bytes", news_percent_and_bytes},
    {"p49_and_256_mib", news_49_percent_and_256_mib},
    {"fields_and_first_read", news_fields_and_first_read},
    {"least_and_whole_rules", news_least_and_whole_rules},
    {"near_uint64_max", news_near_uint64_max},
    {"changed_and_free", news_changed_and_free}
)
