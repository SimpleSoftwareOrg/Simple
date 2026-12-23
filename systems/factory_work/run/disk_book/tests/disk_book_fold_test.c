#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_book/tests/disk_book_bench.h"

static disk_book fold_book;

static void put_size_rec(uint64_t num, uint8_t root, uint8_t state, int64_t time_us) {
    run_disk_size rec = bench_whole_size(num, root, 1000u, "item");
    ev_bytes payload;
    ev_head head;
    rec.state = state;
    if (state == RUN_DISK_STATE_FOUND) {
        rec.bytes = 0u;
        rec.entries = 0u;
        rec.newest_us = 0;
        rec.took_ms = 0u;
    }
    payload = bench_pack_size(&rec, "item");
    head = bench_head(time_us, payload.len);
    disk_book_on_size(&fold_book, &head, payload);
}

static void fold_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(disk_book_root), DISK_BOOK_ROOT_BYTES);
    CHECK_EQ_U64(test, sizeof(disk_book_row), DISK_BOOK_ROW_BYTES);
    CHECK_EQ_U64(test, sizeof(disk_book_due_item), DISK_BOOK_DUE_BYTES);
    CHECK_EQ_U64(test, sizeof(disk_book), DISK_BOOK_BYTES);
}

static void fold_capacity_gone_and_found(ctest_t *test) {
    uint64_t idx;
    const disk_book_row *row;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/root0", BENCH_EPOCH);
    for (idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        put_size_rec(idx + 1u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + (int64_t)idx);
    }
    CHECK_EQ_U64(test, fold_book.used, DISK_BOOK_ROWS);
    CHECK_EQ_U64(test, fold_book.full, 0u);
    put_size_rec(999u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 300);
    CHECK_EQ_U64(test, fold_book.full, 1u);
    CHECK(test, disk_book_find(&fold_book, 999u) == NULL);
    put_size_rec(10u, 0u, RUN_DISK_STATE_GONE, BENCH_EPOCH + 301);
    CHECK_EQ_U64(test, fold_book.used, DISK_BOOK_ROWS - 1u);
    put_size_rec(999u, 0u, RUN_DISK_STATE_FOUND, BENCH_EPOCH + 302);
    row = disk_book_find(&fold_book, 999u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->read_us, 0u);
    CHECK_EQ_U64(test, row->bytes, 0u);
    put_size_rec(999u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 303);
    row = disk_book_find(&fold_book, 999u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->bytes, 1000u);
    CHECK_EQ_U64(test, row->changed, 1u);
}

static void fold_found_keeps_existing_values(ctest_t *test) {
    run_disk_size rec;
    ev_bytes payload;
    ev_head head;
    const disk_book_row *row;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/r0", BENCH_EPOCH);
    put_size_rec(7u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 10);
    (void)memset(&rec, 0, sizeof rec);
    rec.number = 7u;
    rec.root = 0u;
    rec.state = RUN_DISK_STATE_FOUND;
    rec.name_bytes = 7u;
    rec.hidden = 1u;
    rec.cut = 1u;
    payload = bench_pack_size(&rec, "renamed");
    head = bench_head(BENCH_EPOCH + 20, payload.len);
    disk_book_on_size(&fold_book, &head, payload);
    row = disk_book_find(&fold_book, 7u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->bytes, 1000u);
    CHECK_EQ_U64(test, row->read_us, (uint64_t)(BENCH_EPOCH + 10));
    CHECK_EQ_U64(test, row->hidden, 1u);
    CHECK_EQ_U64(test, row->cut, 1u);
    CHECK_EQ_MEM(test, row->name, row->name_bytes, "renamed", 7u);
}

static void fold_max_name_48_and_path_64(ctest_t *test) {
    static char long_path[RUN_DISK_PATH_MAX + 1u];
    static char long_name[RUN_DISK_NAME_MAX + 1u];
    run_disk_size rec;
    ev_bytes payload;
    ev_head head;
    const disk_book_row *row;
    (void)memset(long_path, 'p', RUN_DISK_PATH_MAX);
    long_path[0] = '/';
    long_path[RUN_DISK_PATH_MAX] = '\0';
    (void)memset(long_name, 'f', RUN_DISK_NAME_MAX);
    long_name[RUN_DISK_NAME_MAX] = '\0';
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 3u, long_path, BENCH_EPOCH);
    CHECK_EQ_U64(test, fold_book.roots[3].path_bytes, RUN_DISK_PATH_MAX);
    rec = bench_whole_size(5u, 3u, 4096u, long_name);
    payload = bench_pack_size(&rec, long_name);
    head = bench_head(BENCH_EPOCH + 1, payload.len);
    disk_book_on_size(&fold_book, &head, payload);
    row = disk_book_find(&fold_book, 5u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->name_bytes, RUN_DISK_NAME_MAX);
    CHECK_EQ_MEM(test, fold_book.roots[3].path, RUN_DISK_PATH_MAX, long_path, RUN_DISK_PATH_MAX);
    CHECK_EQ_MEM(test, row->name, RUN_DISK_NAME_MAX, long_name, RUN_DISK_NAME_MAX);
}

static void fold_same_updates_read_and_changed(ctest_t *test) {
    uint64_t nums[2] = {1u, 999u};
    ev_bytes payload = bench_pack_same(nums, 2u);
    ev_head head = bench_head(BENCH_EPOCH + 500, payload.len);
    const disk_book_row *row;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/r0", BENCH_EPOCH);
    put_size_rec(1u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 10);
    row = disk_book_find(&fold_book, 1u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->changed, 1u);
    disk_book_on_same(&fold_book, &head, payload);
    row = disk_book_find(&fold_book, 1u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->read_us, (uint64_t)(BENCH_EPOCH + 500));
    CHECK_EQ_U64(test, row->changed, 0u);
    CHECK_EQ_U64(test, fold_book.odd, 0u);
}

static void fold_same_on_a_row_never_read(ctest_t *test) {
    uint64_t nums[2] = {1u, 2u};
    ev_bytes payload;
    ev_head head;
    const disk_book_row *row;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/r0", BENCH_EPOCH);
    put_size_rec(1u, 0u, RUN_DISK_STATE_FOUND, BENCH_EPOCH + 10);
    put_size_rec(2u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 10);
    payload = bench_pack_same(nums, 2u);
    head = bench_head(BENCH_EPOCH + 500, payload.len);
    disk_book_on_same(&fold_book, &head, payload);
    CHECK_EQ_U64(test, fold_book.odd, 1u);
    CHECK_EQ_U64(test, disk_book_find(&fold_book, 1u)->read_us, 0u);
    CHECK_EQ_U64(test, disk_book_find(&fold_book, 2u)->read_us, (uint64_t)(BENCH_EPOCH + 500));
    put_size_rec(1u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 600);
    row = disk_book_find(&fold_book, 1u);
    CHECK_EQ_U64(test, row->base_bytes, 1000u);
    CHECK_EQ_U64(test, row->base_us, (uint64_t)(BENCH_EPOCH + 600));
}

static void fold_replace_swap_move_gone(ctest_t *test) {
    run_disk_free gone_rec;
    ev_bytes payload;
    ev_head head;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/alpha", BENCH_EPOCH);
    bench_add_root(&fold_book, 1u, "/fake/beta", BENCH_EPOCH);
    put_size_rec(10u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 1);
    put_size_rec(20u, 1u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 2);
    bench_add_root(&fold_book, 0u, "/fake/gamma", BENCH_EPOCH + 100);
    CHECK(test, disk_book_find(&fold_book, 10u) == NULL);
    CHECK(test, disk_book_find(&fold_book, 20u) != NULL);
    CHECK_EQ_U64(test, fold_book.roots[0].mark_us, (uint64_t)(BENCH_EPOCH + 100));
    bench_add_root(&fold_book, 2u, "/fake/beta", BENCH_EPOCH + 200);
    CHECK(test, disk_book_find(&fold_book, 20u) == NULL);
    CHECK_EQ_U64(test, fold_book.roots[1].path_bytes, 0u);
    CHECK_EQ_U64(test, fold_book.roots[1].state, RUN_DISK_STATE_GONE);
    put_size_rec(30u, 2u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 201);
    (void)memset(&gone_rec, 0, sizeof gone_rec);
    gone_rec.root = 2u;
    gone_rec.state = RUN_DISK_STATE_GONE;
    gone_rec.path_bytes = 10u;
    payload = bench_pack_free(&gone_rec, "/fake/beta");
    head = bench_head(BENCH_EPOCH + 300, payload.len);
    disk_book_on_free(&fold_book, &head, payload);
    CHECK(test, disk_book_find(&fold_book, 30u) == NULL);
    CHECK_EQ_U64(test, fold_book.roots[2].state, RUN_DISK_STATE_GONE);
    CHECK_EQ_U64(test, fold_book.used, 0u);
}

static void fold_swap_paths(ctest_t *test) {
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/alpha", BENCH_EPOCH);
    bench_add_root(&fold_book, 1u, "/fake/beta", BENCH_EPOCH);
    put_size_rec(10u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 1);
    put_size_rec(20u, 1u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 2);
    bench_add_root(&fold_book, 0u, "/fake/beta", BENCH_EPOCH + 10);
    CHECK(test, disk_book_find(&fold_book, 10u) == NULL);
    CHECK(test, disk_book_find(&fold_book, 20u) == NULL);
    CHECK_EQ_U64(test, fold_book.roots[1].state, RUN_DISK_STATE_GONE);
    CHECK_EQ_MEM(test, fold_book.roots[0].path, fold_book.roots[0].path_bytes, "/fake/beta", 10u);
    bench_add_root(&fold_book, 1u, "/fake/alpha", BENCH_EPOCH + 20);
    CHECK_EQ_MEM(test, fold_book.roots[1].path, fold_book.roots[1].path_bytes, "/fake/alpha", 11u);
    CHECK_EQ_U64(test, fold_book.used, 0u);
}

static void fold_row_switches_root(ctest_t *test) {
    const disk_book_row *row;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/r0", BENCH_EPOCH);
    bench_add_root(&fold_book, 1u, "/fake/r1", BENCH_EPOCH);
    put_size_rec(55u, 0u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 1);
    put_size_rec(55u, 1u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 50);
    row = disk_book_find(&fold_book, 55u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->root, 1u);
    CHECK_EQ_U64(test, row->base_us, (uint64_t)(BENCH_EPOCH + 50));
    CHECK_EQ_U64(test, fold_book.used, 1u);
}

static void put_free_rec(uint64_t free_bytes, uint8_t state, int64_t time_us) {
    run_disk_free rec;
    ev_bytes payload;
    ev_head head;
    (void)memset(&rec, 0, sizeof rec);
    rec.free = free_bytes;
    rec.size = free_bytes;
    rec.floor = BENCH_GIB;
    rec.path_bytes = 8u;
    rec.state = state;
    payload = bench_pack_free(&rec, "/fake/r0");
    head = bench_head(time_us, payload.len);
    disk_book_on_free(&fold_book, &head, payload);
}

static void fold_unreadable_root_is_not_empty(ctest_t *test) {
    const disk_book_root *root = &fold_book.roots[0];
    int64_t half_hour = (int64_t)(UINT64_C(30) * BENCH_MIN_US);
    disk_book_init(&fold_book);
    put_free_rec(0u, RUN_DISK_STATE_UNREADABLE, BENCH_EPOCH - half_hour);
    CHECK_EQ_U64(test, root->mark_us, 0u);
    put_free_rec(900u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH);
    CHECK_EQ_U64(test, root->mark_free, 900u);
    put_free_rec(0u, RUN_DISK_STATE_UNREADABLE, BENCH_EPOCH + half_hour);
    CHECK_EQ_U64(test, root->state, RUN_DISK_STATE_UNREADABLE);
    CHECK_EQ_U64(test, root->free, 900u);
    CHECK_EQ_U64(test, root->size, 900u);
    CHECK_EQ_U64(test, root->next_free, 900u);
    CHECK_EQ_U64(test, root->seen_us, (uint64_t)(BENCH_EPOCH + half_hour));
}

static void fold_marks_move_after_half_an_hour(ctest_t *test) {
    const disk_book_root *root = &fold_book.roots[0];
    int64_t half_hour = (int64_t)(UINT64_C(30) * BENCH_MIN_US);
    disk_book_init(&fold_book);
    put_free_rec(900u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH);
    put_free_rec(800u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + half_hour - 1);
    CHECK_EQ_U64(test, root->next_free, 900u);
    put_free_rec(700u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + half_hour);
    CHECK_EQ_U64(test, root->mark_free, 900u);
    CHECK_EQ_U64(test, root->next_free, 700u);
    put_free_rec(600u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 2 * half_hour);
    CHECK_EQ_U64(test, root->mark_free, 700u);
    CHECK_EQ_U64(test, root->mark_us, (uint64_t)(BENCH_EPOCH + half_hour));
    CHECK_EQ_U64(test, root->next_free, 600u);
}

static void fold_marks_after_a_quiet_time(ctest_t *test) {
    const disk_book_root *root = &fold_book.roots[0];
    int64_t minute = (int64_t)BENCH_MIN_US;
    disk_book_init(&fold_book);
    put_free_rec(900u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH);
    put_free_rec(800u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 5 * minute);
    put_free_rec(700u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 60 * minute - 1);
    CHECK_EQ_U64(test, root->mark_free, 900u);
    CHECK_EQ_U64(test, root->mark_us, (uint64_t)BENCH_EPOCH);
    disk_book_init(&fold_book);
    put_free_rec(900u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH);
    put_free_rec(800u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 5 * minute);
    put_free_rec(700u, RUN_DISK_STATE_WHOLE, BENCH_EPOCH + 60 * minute);
    CHECK_EQ_U64(test, root->mark_free, 800u);
    CHECK_EQ_U64(test, root->mark_us, (uint64_t)(BENCH_EPOCH + 30 * minute));
    CHECK_EQ_U64(test, root->next_free, 700u);
}

static void check_odd_case(ctest_t *test, const run_disk_size *bad, const char *name, uint32_t bad_len) {
    ev_bytes payload = bench_pack_size(bad, name);
    ev_head head;
    const disk_book_row *row;
    uint32_t before_odd = fold_book.odd;
    payload.len = bad_len;
    head = bench_head(BENCH_EPOCH + 100, bad_len);
    disk_book_on_size(&fold_book, &head, payload);
    CHECK_EQ_U64(test, fold_book.odd, before_odd + 1u);
    row = disk_book_find(&fold_book, bad->number);
    if (row != NULL) {
        CHECK_EQ_U64(test, row->label, RUN_DISK_LABEL_UNKNOWN);
        CHECK_EQ_U64(test, row->reason, 0u);
    }
}

static void seed_garbage_row(uint64_t num) {
    run_disk_size base = bench_whole_size(num, 0u, 1000u, "bad");
    ev_bytes payload;
    ev_head head;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/r0", BENCH_EPOCH);
    base.label = RUN_DISK_LABEL_GARBAGE;
    base.reason = 5u;
    payload = bench_pack_size(&base, "bad");
    head = bench_head(BENCH_EPOCH + 1, payload.len);
    disk_book_on_size(&fold_book, &head, payload);
}

static void check_odd_on_garbage(ctest_t *test, const run_disk_size *bad, const char *name, uint32_t bad_len) {
    const disk_book_row *row;
    seed_garbage_row(bad->number);
    row = disk_book_find(&fold_book, bad->number);
    CHECK(test, row != NULL);
    if (row != NULL) {
        CHECK_EQ_U64(test, row->label, RUN_DISK_LABEL_GARBAGE);
    }
    check_odd_case(test, bad, name, bad_len);
}

static void fold_odd_size_variants(ctest_t *test) {
    run_disk_size bad = bench_whole_size(77u, 0u, 0u, "bad");
    bad.state = RUN_DISK_STATE_FOUND;
    bad.entries = 0u;
    bad.newest_us = 0;
    bad.took_ms = 0u;
    bad.bytes = 1u;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad.bytes = 0u;
    bad.rebuild_bytes = 1u;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad.rebuild_bytes = 0u;
    bad.entries = 1u;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad = bench_whole_size(77u, 0u, 1000u, "bad");
    bad.state = RUN_DISK_STATE_TIME;
    bad.label = RUN_DISK_LABEL_GARBAGE;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad = bench_whole_size(77u, 0u, 1000u, "bad");
    bad.state = RUN_DISK_STATE_DEPTH;
    bad.label = RUN_DISK_LABEL_REBUILD;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
}

static void fold_odd_more_variants(ctest_t *test) {
    run_disk_size bad = bench_whole_size(77u, 0u, 1000u, "bad");
    bad.rebuild_bytes = 1001u;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad = bench_whole_size(77u, 0u, 1000u, "bad");
    bad.newest_us = -1;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad = bench_whole_size(77u, 0u, 1000u, "bad");
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 2u);
    bad = bench_whole_size(77u, 5u, 1000u, "bad");
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad = bench_whole_size(77u, 0u, 0u, "bad");
    bad.state = RUN_DISK_STATE_FOUND;
    bad.entries = 0u;
    bad.newest_us = 0;
    bad.took_ms = 1u;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    bad.took_ms = 0u;
    bad.newest_us = 1;
    check_odd_on_garbage(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
}

static void fold_odd_without_row_and_other_kinds(ctest_t *test) {
    run_disk_size bad = bench_whole_size(88u, 0u, 100u, "bad");
    run_disk_free free_bad;
    uint64_t nums[1] = {1u};
    ev_bytes payload;
    ev_head head;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/r0", BENCH_EPOCH);
    bad.rebuild_bytes = 200u;
    check_odd_case(test, &bad, "bad", RUN_DISK_SIZE_BYTES + 3u);
    CHECK(test, disk_book_find(&fold_book, 88u) == NULL);
    (void)memset(&free_bad, 0, sizeof free_bad);
    free_bad.path_bytes = 0u;
    payload = bench_pack_free(&free_bad, "");
    head = bench_head(BENCH_EPOCH + 1, payload.len);
    disk_book_on_free(&fold_book, &head, payload);
    CHECK_EQ_U64(test, fold_book.odd, 2u);
    payload = bench_pack_same(nums, 1u);
    payload.len = RUN_DISK_SAME_BYTES + 3u;
    head = bench_head(BENCH_EPOCH + 2, payload.len);
    disk_book_on_same(&fold_book, &head, payload);
    CHECK_EQ_U64(test, fold_book.odd, 3u);
    CHECK_EQ_U64(test, fold_book.used, 0u);
}

static void seed_labelled_row(uint64_t number, uint64_t bytes, uint64_t rebuild, uint8_t reason) {
    run_disk_size rec = bench_whole_size(number, 0u, bytes, "oldname");
    ev_bytes payload;
    ev_head head;
    disk_book_init(&fold_book);
    bench_add_root(&fold_book, 0u, "/fake/r0", BENCH_EPOCH);
    rec.rebuild_bytes = rebuild;
    rec.label = RUN_DISK_LABEL_GARBAGE;
    rec.reason = reason;
    rec.run_id = 42u;
    payload = bench_pack_size(&rec, "oldname");
    head = bench_head(BENCH_EPOCH + 10, payload.len);
    disk_book_on_size(&fold_book, &head, payload);
}

static void put_found_label(uint64_t number, uint8_t label, uint8_t reason, uint64_t run_id) {
    run_disk_size rec;
    ev_bytes payload;
    ev_head head;
    (void)memset(&rec, 0, sizeof rec);
    rec.number = number;
    rec.root = 0u;
    rec.state = RUN_DISK_STATE_FOUND;
    rec.label = label;
    rec.reason = reason;
    rec.run_id = run_id;
    rec.name_bytes = 6u;
    payload = bench_pack_size(&rec, "mirror");
    head = bench_head(BENCH_EPOCH + 20, payload.len);
    disk_book_on_size(&fold_book, &head, payload);
}

static void fold_found_takes_record_label_and_keeps_sizes(ctest_t *test) {
    const disk_book_row *row;
    seed_labelled_row(12u, 2000u, 500u, 11u);
    put_found_label(12u, RUN_DISK_LABEL_UNKNOWN, 0u, 0u);
    row = disk_book_find(&fold_book, 12u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->label, RUN_DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, row->reason, 0u);
    CHECK_EQ_U64(test, row->run_id, 0u);
    CHECK_EQ_U64(test, row->bytes, 2000u);
    CHECK_EQ_U64(test, row->rebuild_bytes, 500u);
    CHECK_EQ_U64(test, row->entries, 10u);
    CHECK_EQ_U64(test, row->newest_us, (uint64_t)BENCH_EPOCH);
    CHECK_EQ_U64(test, row->read_us, (uint64_t)(BENCH_EPOCH + 10));
    CHECK_EQ_U64(test, row->base_bytes, 2000u);
    CHECK_EQ_U64(test, row->base_us, (uint64_t)(BENCH_EPOCH + 10));
    CHECK_EQ_MEM(test, row->name, row->name_bytes, "mirror", 6u);
}

static void fold_found_takes_keep_label_too(ctest_t *test) {
    const disk_book_row *row;
    seed_labelled_row(13u, 3000u, 0u, 5u);
    put_found_label(13u, RUN_DISK_LABEL_KEEP, 10u, 99u);
    row = disk_book_find(&fold_book, 13u);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->label, RUN_DISK_LABEL_KEEP);
    CHECK_EQ_U64(test, row->reason, 10u);
    CHECK_EQ_U64(test, row->run_id, 99u);
    CHECK_EQ_U64(test, row->bytes, 3000u);
    CHECK_EQ_U64(test, row->base_bytes, 3000u);
    CHECK_EQ_U64(test, row->read_us, (uint64_t)(BENCH_EPOCH + 10));
}

CTEST_SUITE(
    "disk_book_fold",
    {"sizes_pinned", fold_sizes_pinned},
    {"unreadable_root_is_not_empty", fold_unreadable_root_is_not_empty},
    {"marks_move_after_half_an_hour", fold_marks_move_after_half_an_hour},
    {"capacity_gone_and_found", fold_capacity_gone_and_found},
    {"found_keeps_existing_values", fold_found_keeps_existing_values},
    {"found_takes_record_label_and_keeps_sizes", fold_found_takes_record_label_and_keeps_sizes},
    {"found_takes_keep_label_too", fold_found_takes_keep_label_too},
    {"max_name_48_and_path_64", fold_max_name_48_and_path_64},
    {"same_updates_read_and_changed", fold_same_updates_read_and_changed},
    {"same_on_a_row_never_read", fold_same_on_a_row_never_read},
    {"marks_after_a_quiet_time", fold_marks_after_a_quiet_time},
    {"replace_swap_move_gone", fold_replace_swap_move_gone},
    {"swap_paths", fold_swap_paths},
    {"row_switches_root", fold_row_switches_root},
    {"odd_size_variants", fold_odd_size_variants},
    {"odd_more_variants", fold_odd_more_variants},
    {"odd_without_row_and_other_kinds", fold_odd_without_row_and_other_kinds}
)
