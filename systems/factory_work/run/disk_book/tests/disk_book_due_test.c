#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_book/tests/disk_book_bench.h"

static disk_book due_table;
static disk_book_due_item due_items[DISK_BOOK_DUE_MAX];

typedef struct due_row_spec {
    uint64_t number;
    uint64_t bytes;
    uint64_t base_bytes;
    int64_t read_us;
    uint32_t took_ms;
    uint8_t root;
} due_row_spec;

static void put_read_row(const due_row_spec *spec) {
    run_disk_size rec = bench_whole_size(spec->number, spec->root, spec->base_bytes, "folder");
    ev_bytes payload;
    ev_head head;
    rec.took_ms = spec->took_ms;
    payload = bench_pack_size(&rec, "folder");
    head = bench_head(spec->read_us - 1000, payload.len);
    disk_book_on_size(&due_table, &head, payload);
    rec.bytes = spec->bytes;
    payload = bench_pack_size(&rec, "folder");
    head = bench_head(spec->read_us, payload.len);
    disk_book_on_size(&due_table, &head, payload);
}

static void due_borders_one_second(ctest_t *test) {
    int64_t now = BENCH_EPOCH + (int64_t)BENCH_DAY_US;
    due_row_spec first = {1u, 100u, 100u, now - (int64_t)(BENCH_HOUR_US - BENCH_SEC_US), 1000u, 0u};
    due_row_spec second = {2u, 100u, 95u, now - (int64_t)(UINT64_C(6) * BENCH_HOUR_US - BENCH_SEC_US), 1000u, 3u};
    due_row_spec third = {3u, 100u, 100u, now - (int64_t)(BENCH_DAY_US - BENCH_SEC_US), 1000u, 3u};
    disk_book_init(&due_table);
    bench_add_root(&due_table, 0u, "/fake/r0", BENCH_EPOCH);
    bench_add_root(&due_table, 3u, "/fake/r3", BENCH_EPOCH);
    put_read_row(&first);
    put_read_row(&second);
    put_read_row(&third);
    CHECK_EQ_U64(test, disk_book_due(&due_table, now, due_items, DISK_BOOK_DUE_MAX), 0u);
    CHECK_EQ_U64(test, disk_book_due(&due_table, now + (int64_t)BENCH_SEC_US, due_items, DISK_BOOK_DUE_MAX), 3u);
    CHECK_EQ_U64(test, due_items[0].number, 3u);
    CHECK_EQ_U64(test, due_items[1].number, 2u);
    CHECK_EQ_U64(test, due_items[2].number, 1u);
}

static void due_40_rows_give_right_32(ctest_t *test) {
    uint32_t idx;
    uint32_t total;
    int64_t now = BENCH_EPOCH + (int64_t)(UINT64_C(10) * BENCH_DAY_US);
    disk_book_init(&due_table);
    bench_add_root(&due_table, 0u, "/fake/r0", BENCH_EPOCH);
    for (idx = 0u; idx < 35u; idx++) {
        due_row_spec spec = {100u + idx, 100u, 100u, BENCH_EPOCH + (int64_t)((uint64_t)idx * BENCH_MIN_US), 1000u, 0u};
        put_read_row(&spec);
    }
    for (idx = 0u; idx < 5u; idx++) {
        run_disk_size found = bench_whole_size(200u + idx, 0u, 0u, "found");
        ev_bytes payload;
        ev_head head;
        found.entries = 0u;
        found.newest_us = 0;
        found.took_ms = 0u;
        found.state = RUN_DISK_STATE_FOUND;
        payload = bench_pack_size(&found, "found");
        head = bench_head(now, payload.len);
        disk_book_on_size(&due_table, &head, payload);
    }
    total = disk_book_due(&due_table, now, due_items, DISK_BOOK_DUE_MAX);
    CHECK_EQ_U64(test, total, 40u);
    CHECK_EQ_U64(test, due_items[0].number, 200u);
    CHECK_EQ_U64(test, due_items[1].number, 100u);
    CHECK_EQ_U64(test, due_items[8].number, 204u);
    CHECK_EQ_U64(test, due_items[10].number, 105u);
    CHECK_EQ_U64(test, due_items[31].number, 126u);
}

static void put_root_state(uint8_t root, const char *path, uint8_t state, int64_t time_us) {
    run_disk_free rec;
    ev_bytes payload;
    ev_head head;
    (void)memset(&rec, 0, sizeof rec);
    rec.path_bytes = 8u;
    rec.root = root;
    rec.state = state;
    payload = bench_pack_free(&rec, path);
    head = bench_head(time_us, payload.len);
    disk_book_on_free(&due_table, &head, payload);
}

static void due_unreadable_root_starves_nobody(ctest_t *test) {
    int64_t now = BENCH_EPOCH + (int64_t)(UINT64_C(10) * BENCH_DAY_US);
    due_row_spec good = {900u, 100u, 100u, now - (int64_t)BENCH_DAY_US, 1000u, 4u};
    uint32_t idx;
    disk_book_init(&due_table);
    bench_add_root(&due_table, 3u, "/fake/r3", BENCH_EPOCH);
    bench_add_root(&due_table, 4u, "/fake/r4", BENCH_EPOCH);
    for (idx = 0u; idx < 40u; idx++) {
        due_row_spec old = {100u + idx, 100u, 100u, BENCH_EPOCH + 2000, 1000u, 3u};
        put_read_row(&old);
    }
    put_read_row(&good);
    CHECK_EQ_U64(test, disk_book_due(&due_table, now, due_items, DISK_BOOK_DUE_MAX), 41u);
    put_root_state(3u, "/fake/r3", RUN_DISK_STATE_UNREADABLE, now);
    CHECK_EQ_U64(test, disk_book_due(&due_table, now, due_items, DISK_BOOK_DUE_MAX), 1u);
    CHECK_EQ_U64(test, due_items[0].number, 900u);
    put_root_state(3u, "/fake/r3", RUN_DISK_STATE_WHOLE, now);
    CHECK_EQ_U64(test, disk_book_due(&due_table, now, due_items, DISK_BOOK_DUE_MAX), 41u);
    due_table.roots[3].state = RUN_DISK_STATE_GONE;
    CHECK_EQ_U64(test, disk_book_due(&due_table, now, due_items, DISK_BOOK_DUE_MAX), 1u);
}

static void due_limits(ctest_t *test) {
    int64_t now = BENCH_EPOCH + (int64_t)BENCH_DAY_US;
    due_row_spec row1 = {1u, 100u, 100u, now - (int64_t)(BENCH_HOUR_US + 3u), 1000u, 0u};
    due_row_spec row2 = {2u, 100u, 100u, now - (int64_t)(BENCH_HOUR_US + 2u), 200000u, 0u};
    due_row_spec row3 = {3u, 100u, 100u, now - (int64_t)(BENCH_HOUR_US + 1u), 1500000u, 0u};
    due_row_spec row4 = {4u, 100u, 100u, now - (int64_t)BENCH_HOUR_US, UINT32_MAX, 0u};
    disk_book_init(&due_table);
    bench_add_root(&due_table, 0u, "/fake/r0", BENCH_EPOCH);
    put_read_row(&row1);
    put_read_row(&row2);
    put_read_row(&row3);
    put_read_row(&row4);
    CHECK_EQ_U64(test, disk_book_due(&due_table, now, due_items, DISK_BOOK_DUE_MAX), 4u);
    CHECK_EQ_U64(test, due_items[0].limit_s, 300u);
    CHECK_EQ_U64(test, due_items[1].limit_s, 400u);
    CHECK_EQ_U64(test, due_items[2].limit_s, 2400u);
    CHECK_EQ_U64(test, due_items[3].limit_s, 2400u);
}

static void due_base_and_growth(ctest_t *test) {
    const disk_book_row *row;
    run_disk_size rec;
    ev_bytes payload;
    ev_head head;
    disk_book_init(&due_table);
    bench_add_root(&due_table, 0u, "/fake/r0", BENCH_EPOCH);
    rec = bench_whole_size(7u, 0u, 1000u, "grow");
    payload = bench_pack_size(&rec, "grow");
    head = bench_head(BENCH_EPOCH, payload.len);
    disk_book_on_size(&due_table, &head, payload);
    rec.bytes = 5000u;
    payload = bench_pack_size(&rec, "grow");
    head = bench_head(BENCH_EPOCH + (int64_t)(BENCH_DAY_US - BENCH_MIN_US), payload.len);
    disk_book_on_size(&due_table, &head, payload);
    row = disk_book_find(&due_table, 7u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->base_bytes, 1000u);
    rec.bytes = 26000u;
    payload = bench_pack_size(&rec, "grow");
    head = bench_head(BENCH_EPOCH + (int64_t)BENCH_DAY_US, payload.len);
    disk_book_on_size(&due_table, &head, payload);
    row = disk_book_find(&due_table, 7u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->base_bytes, 5000u);
    CHECK_EQ_U64(test, row->base_us, (uint64_t)(BENCH_EPOCH + (int64_t)(BENCH_DAY_US - BENCH_MIN_US)));
}

static void due_growth_guards_and_uint64_max(ctest_t *test) {
    disk_book_row row;
    (void)memset(&row, 0, sizeof row);
    row.used = 1u;
    row.base_bytes = 0u;
    row.base_us = BENCH_EPOCH;
    row.bytes = UINT64_C(25000);
    row.read_us = BENCH_EPOCH + (int64_t)(UINT64_C(25) * BENCH_HOUR_US);
    CHECK_EQ_U64(test, disk_book_growth(&row), 1000u);
    row.bytes = 100u;
    row.base_bytes = 200u;
    CHECK_EQ_U64(test, disk_book_growth(&row), 0u);
    row.bytes = 500u;
    row.state = RUN_DISK_STATE_TIME;
    CHECK_EQ_U64(test, disk_book_growth(&row), 0u);
    row.state = RUN_DISK_STATE_WHOLE;
    row.base_state = RUN_DISK_STATE_DEPTH;
    CHECK_EQ_U64(test, disk_book_growth(&row), 0u);
    row.base_state = RUN_DISK_STATE_WHOLE;
    row.read_us = row.base_us + (int64_t)(BENCH_HOUR_US - 1u);
    CHECK_EQ_U64(test, disk_book_growth(&row), 0u);
    row.read_us = row.base_us - 10;
    CHECK_EQ_U64(test, disk_book_growth(&row), 0u);
    row.base_bytes = 0u;
    row.bytes = UINT64_MAX;
    row.read_us = row.base_us + (int64_t)(UINT64_C(2) * BENCH_HOUR_US);
    CHECK_EQ_U64(test, disk_book_growth(&row), UINT64_MAX / 2u);
}

static void due_backwards_time(ctest_t *test) {
    due_row_spec spec = {1u, 100u, 100u, BENCH_EPOCH, 1000u, 0u};
    disk_book_init(&due_table);
    bench_add_root(&due_table, 0u, "/fake/r0", BENCH_EPOCH);
    put_read_row(&spec);
    CHECK_EQ_U64(test, disk_book_due(&due_table, BENCH_EPOCH - 1000000, due_items, DISK_BOOK_DUE_MAX), 0u);
}

CTEST_SUITE(
    "disk_book_due",
    {"borders_one_second", due_borders_one_second},
    {"rows_40_give_right_32", due_40_rows_give_right_32},
    {"unreadable_root_starves_nobody", due_unreadable_root_starves_nobody},
    {"limits", due_limits},
    {"base_and_growth", due_base_and_growth},
    {"growth_guards_and_uint64_max", due_growth_guards_and_uint64_max},
    {"backwards_time", due_backwards_time}
)
