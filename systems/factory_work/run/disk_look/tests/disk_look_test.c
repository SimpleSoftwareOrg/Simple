#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/disk_watch/disk_watch_cli.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_look/disk_look.h"

static const uint64_t TEST_GIB = UINT64_C(1073741824);
static const uint64_t TEST_MIN_US = UINT64_C(60000000);
static const uint64_t TEST_HOUR_US = UINT64_C(3600000000);
static const uint64_t TEST_DAY_US = UINT64_C(86400000000);
static const int64_t TEST_EPOCH = INT64_C(1700000000000000);

static disk_book test_book;
static disk_book test_snap;
static disk_book_due_item test_due_buf[DISK_BOOK_DUE_MAX];
static disk_look_plan test_plan;
static core_buf_t test_buf;
static char test_room[DISK_LOOK_TEXT_MAX];
static disk_watch_args_t test_parsed;
static unsigned char test_free_wire[RUN_DISK_FREE_BYTES + RUN_DISK_PATH_MAX];
static unsigned char test_size_wire[RUN_DISK_SIZE_BYTES + RUN_DISK_NAME_MAX];

typedef struct test_row_cfg {
    uint64_t number;
    uint64_t bytes;
    uint64_t base_bytes;
    int64_t read_us;
    uint32_t took_ms;
    uint8_t root;
    uint8_t state;
} test_row_cfg;

static ev_head test_make_head(int64_t time_us, uint32_t len) {
    ev_head head;
    (void)memset(&head, 0, sizeof head);
    head.len = len;
    head.time_us = time_us;
    return head;
}

static uint16_t test_str_len(const char *text) {
    uint16_t len = 0u;
    while (text[len] != '\0' && len < UINT16_MAX) {
        len++;
    }
    return len;
}

static void test_add_root(uint8_t root, const char *path, uint64_t free_bytes, int64_t time_us) {
    run_disk_free rec;
    uint16_t plen = test_str_len(path);
    ev_bytes payload;
    ev_head head;
    (void)memset(&rec, 0, sizeof rec);
    (void)memset(test_free_wire, 0, sizeof test_free_wire);
    rec.free = free_bytes;
    rec.size = UINT64_C(500) * TEST_GIB;
    rec.floor = UINT64_C(20) * TEST_GIB;
    rec.path_bytes = plen;
    rec.root = root;
    rec.state = RUN_DISK_STATE_WHOLE;
    (void)memcpy(test_free_wire, &rec, RUN_DISK_FREE_BYTES);
    (void)memcpy(test_free_wire + RUN_DISK_FREE_BYTES, path, plen);
    payload = (ev_bytes){.bytes = test_free_wire, .len = RUN_DISK_FREE_BYTES + (uint32_t)plen};
    head = test_make_head(time_us, payload.len);
    disk_book_on_free(&test_book, &head, payload);
}

static void test_send_size(const test_row_cfg *cfg, uint64_t bytes, int64_t time_us) {
    run_disk_size rec;
    const char *name = "folder";
    uint16_t nlen = test_str_len(name);
    ev_bytes payload;
    ev_head head;
    (void)memset(&rec, 0, sizeof rec);
    (void)memset(test_size_wire, 0, sizeof test_size_wire);
    rec.number = cfg->number;
    rec.bytes = bytes;
    rec.entries = 10u;
    rec.newest_us = TEST_EPOCH;
    rec.took_ms = cfg->took_ms;
    rec.name_bytes = nlen;
    rec.root = cfg->root;
    rec.state = cfg->state;
    (void)memcpy(test_size_wire, &rec, RUN_DISK_SIZE_BYTES);
    (void)memcpy(test_size_wire + RUN_DISK_SIZE_BYTES, name, nlen);
    payload = (ev_bytes){.bytes = test_size_wire, .len = RUN_DISK_SIZE_BYTES + (uint32_t)nlen};
    head = test_make_head(time_us, payload.len);
    disk_book_on_size(&test_book, &head, payload);
}

static void test_put_row(const test_row_cfg *cfg) {
    if (cfg->read_us == 0) {
        test_send_size(cfg, 0u, TEST_EPOCH);
        return;
    }
    test_send_size(cfg, cfg->base_bytes, cfg->read_us - 1000);
    test_send_size(cfg, cfg->bytes, cfg->read_us);
}

static bool test_parse_list(ctest_t *test, uint32_t want_items, uint32_t *now_count) {
    char *words[] = {"factory-disk", "watch", "900", test_room, "/fake/r0:20:1", "/fake/r1:20:1"};
    CHECK(test, core_buf_cstr(&test_buf) == test_room);
    CHECK(test, disk_watch_cli_parse(6, words, &test_parsed));
    CHECK_EQ_U64(test, test_parsed.item_count, want_items);
    CHECK_EQ_U64(test, test_plan.items, want_items);
    *now_count = 0u;
    for (uint32_t idx = 0u; idx < test_parsed.item_count; idx++) {
        *now_count += test_parsed.items[idx].urgent ? 1u : 0u;
    }
    return true;
}

static bool test_run_write(ctest_t *test, int64_t now_us, int64_t last_read_us) {
    bool wrote;
    (void)memset(&test_plan, 0xaa, sizeof test_plan);
    (void)memcpy(&test_snap, &test_book, sizeof test_book);
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    disk_look_ask ask = {.book = &test_book, .room = test_due_buf, .now_us = now_us, .last_read_us = last_read_us};
    wrote = disk_look_write(&ask, &test_buf, &test_plan);
    CHECK_EQ_MEM(test, &test_book, sizeof test_book, &test_snap, sizeof test_snap);
    return wrote;
}

static void test_set_mark(uint8_t root, uint64_t mark_free, uint64_t free_bytes, int64_t mark_us) {
    test_book.roots[root].mark_free = mark_free;
    test_book.roots[root].free = free_bytes;
    test_book.roots[root].mark_us = mark_us;
}

static void test_empty_and_forty_whole(ctest_t *test) {
    int64_t now = TEST_EPOCH + (int64_t)(UINT64_C(5) * TEST_DAY_US);
    uint32_t idx;
    uint32_t now_count = 99u;
    disk_book_init(&test_book);
    CHECK(test, test_run_write(test, now, 0));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), "none");
    CHECK_EQ_U64(test, test_plan.items, 0u);
    CHECK_EQ_U64(test, test_plan.waiting, 0u);
    CHECK_EQ_U64(test, test_plan.hurry, 0u);
    CHECK(test, test_parse_list(test, 0u, &now_count));
    test_add_root(0u, "/fake/r0", UINT64_C(100) * TEST_GIB, TEST_EPOCH);
    for (idx = 0u; idx < 40u; idx++) {
        test_row_cfg cfg = {100u + idx, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)((uint64_t)idx * TEST_MIN_US),
                            1000u, 0u, RUN_DISK_STATE_WHOLE};
        test_put_row(&cfg);
    }
    CHECK(test, test_run_write(test, now, 0));
    CHECK_EQ_U64(test, test_plan.items, 30u);
    CHECK_EQ_U64(test, test_plan.waiting, 10u);
    CHECK(test, test_parse_list(test, 30u, &now_count));
    CHECK_EQ_U64(test, now_count, 0u);
    for (idx = 0u; idx < 30u; idx++) {
        CHECK_EQ_U64(test, test_parsed.items[idx].limit_sec, 60u);
        CHECK_EQ_U64(test, test_parsed.items[idx].number, 100u + idx);
        CHECK_EQ_U64(test, test_parsed.items[idx].root, 0u);
    }
}

static void test_limits_rules(ctest_t *test) {
    int64_t now = TEST_EPOCH + (int64_t)(UINT64_C(5) * TEST_DAY_US);
    uint32_t now_count = 0u;
    test_row_cfg first = {1u, TEST_GIB, TEST_GIB, TEST_EPOCH, 14999u, 0u, RUN_DISK_STATE_WHOLE};
    test_row_cfg second = {2u, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)TEST_MIN_US, 15001u, 0u, RUN_DISK_STATE_WHOLE};
    test_row_cfg third = {3u, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)(2u * TEST_MIN_US), 600000u, 0u, RUN_DISK_STATE_TIME};
    test_row_cfg fourth = {4u, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)(3u * TEST_MIN_US), 900000u, 0u, RUN_DISK_STATE_WHOLE};
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(100) * TEST_GIB, TEST_EPOCH);
    test_put_row(&first);
    test_put_row(&second);
    test_put_row(&third);
    CHECK(test, disk_book_due(&test_book, now, test_due_buf, DISK_BOOK_DUE_MAX) == 3u);
    CHECK(test, test_run_write(test, now, 0));
    CHECK(test, test_parse_list(test, 3u, &now_count));
    CHECK_EQ_U64(test, test_parsed.items[0].limit_sec, 60u);
    CHECK_EQ_U64(test, test_parsed.items[1].limit_sec, 61u);
    CHECK_EQ_U64(test, test_parsed.items[2].limit_sec, test_due_buf[2].limit_s);
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(100) * TEST_GIB, TEST_EPOCH);
    test_put_row(&fourth);
    CHECK(test, test_run_write(test, now, 0));
    CHECK(test, test_parse_list(test, 1u, &now_count));
    CHECK_EQ_U64(test, test_parsed.items[0].limit_sec, 1800u);
}

static void test_check_first_full(ctest_t *test, int64_t now) {
    uint32_t now_count = 0u;
    test_row_cfg one = {11u, TEST_GIB, TEST_GIB, TEST_EPOCH, 450000u, 0u, RUN_DISK_STATE_WHOLE};
    test_row_cfg two = {12u, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)TEST_MIN_US, 1000u, 0u, RUN_DISK_STATE_WHOLE};
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(100) * TEST_GIB, TEST_EPOCH);
    test_put_row(&one);
    test_put_row(&two);
    CHECK(test, test_run_write(test, now, 0));
    CHECK_EQ_U64(test, test_plan.items, 1u);
    CHECK_EQ_U64(test, test_plan.waiting, 1u);
    CHECK(test, test_parse_list(test, 1u, &now_count));
    CHECK_EQ_U64(test, test_parsed.items[0].number, 11u);
    CHECK_EQ_U64(test, test_parsed.items[0].limit_sec, 1800u);
}

static void test_skip_and_first_full(ctest_t *test) {
    int64_t now = TEST_EPOCH + (int64_t)(UINT64_C(5) * TEST_DAY_US);
    uint32_t now_count = 0u;
    test_row_cfg one = {11u, TEST_GIB, TEST_GIB, TEST_EPOCH, 300000u, 0u, RUN_DISK_STATE_WHOLE};
    test_row_cfg two = {12u, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)TEST_MIN_US, 225000u, 0u, RUN_DISK_STATE_WHOLE};
    test_row_cfg three = {13u, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)(2u * TEST_MIN_US), 75000u, 0u, RUN_DISK_STATE_WHOLE};
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(100) * TEST_GIB, TEST_EPOCH);
    test_put_row(&one);
    test_put_row(&two);
    test_put_row(&three);
    CHECK(test, test_run_write(test, now, 0));
    CHECK_EQ_U64(test, test_plan.items, 2u);
    CHECK_EQ_U64(test, test_plan.waiting, 1u);
    CHECK(test, test_parse_list(test, 2u, &now_count));
    CHECK_EQ_U64(test, test_parsed.items[0].number, 11u);
    CHECK_EQ_U64(test, test_parsed.items[0].limit_sec, 1200u);
    CHECK_EQ_U64(test, test_parsed.items[1].number, 13u);
    CHECK_EQ_U64(test, test_parsed.items[1].limit_sec, 300u);
    test_check_first_full(test, now);
}

static void test_overdue_now_flags(ctest_t *test) {
    int64_t now = TEST_EPOCH + (int64_t)(UINT64_C(5) * TEST_DAY_US);
    uint32_t idx;
    uint32_t now_count = 0u;
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(100) * TEST_GIB, TEST_EPOCH);
    for (idx = 0u; idx < 10u; idx++) {
        test_row_cfg cfg = {200u + idx, TEST_GIB, TEST_GIB, TEST_EPOCH + (int64_t)((uint64_t)idx * TEST_MIN_US),
                            1000u, 0u, RUN_DISK_STATE_WHOLE};
        test_put_row(&cfg);
    }
    CHECK(test, test_run_write(test, now, now - (int64_t)TEST_DAY_US));
    CHECK_EQ_U64(test, test_plan.hurry, 0u);
    CHECK(test, test_parse_list(test, 10u, &now_count));
    CHECK_EQ_U64(test, now_count, 8u);
    for (idx = 0u; idx < 10u; idx++) {
        CHECK(test, test_parsed.items[idx].urgent == (idx < 8u));
    }
    CHECK(test, test_run_write(test, now, now - (int64_t)(TEST_DAY_US - 1u)));
    CHECK(test, test_parse_list(test, 10u, &now_count));
    CHECK_EQ_U64(test, now_count, 0u);
    CHECK(test, test_run_write(test, now, 0));
    CHECK(test, test_parse_list(test, 10u, &now_count));
    CHECK_EQ_U64(test, now_count, 0u);
}

static void test_fell_boundaries(ctest_t *test) {
    disk_book_root root;
    int64_t now = TEST_EPOCH + (int64_t)TEST_DAY_US;
    (void)memset(&root, 0, sizeof root);
    root.path_bytes = 8u;
    root.state = RUN_DISK_STATE_WHOLE;
    root.mark_free = UINT64_C(50) * TEST_GIB;
    root.free = UINT64_C(40) * TEST_GIB;
    root.mark_us = now - (int64_t)TEST_HOUR_US;
    CHECK(test, disk_look_fell(&root, now));
    root.free = UINT64_C(40) * TEST_GIB + 1u;
    CHECK(test, !disk_look_fell(&root, now));
    root.free = UINT64_C(40) * TEST_GIB;
    root.mark_us = now - (int64_t)(TEST_HOUR_US + 1u);
    CHECK(test, !disk_look_fell(&root, now));
    root.mark_us = now + 1;
    CHECK(test, !disk_look_fell(&root, now));
    root.mark_us = now - (int64_t)TEST_MIN_US;
    root.free = UINT64_C(60) * TEST_GIB;
    CHECK(test, !disk_look_fell(&root, now));
    root.free = UINT64_C(40) * TEST_GIB;
    root.state = RUN_DISK_STATE_GONE;
    CHECK(test, !disk_look_fell(&root, now));
    root.state = RUN_DISK_STATE_UNREADABLE;
    CHECK(test, !disk_look_fell(&root, now));
    root.state = RUN_DISK_STATE_WHOLE;
    root.mark_free = 0u;
    CHECK(test, !disk_look_fell(&root, now));
    CHECK(test, !disk_look_fell(NULL, now));
}

static void test_seed_hurry_case(int64_t mark) {
    test_row_cfg r0_row = {10u, 90u * TEST_GIB, 10u * TEST_GIB, mark - (int64_t)TEST_MIN_US, 1000u, 0u, RUN_DISK_STATE_WHOLE};
    test_row_cfg r1_big_size = {21u, 30u * TEST_GIB, 28u * TEST_GIB, mark - (int64_t)TEST_MIN_US, 1000u, 1u, RUN_DISK_STATE_WHOLE};
    test_row_cfg r1_small_size = {22u, 10u * TEST_GIB, 8u * TEST_GIB, mark - (int64_t)TEST_MIN_US, 1000u, 1u, RUN_DISK_STATE_WHOLE};
    test_row_cfg r1_big_diff = {23u, 15u * TEST_GIB, 10u * TEST_GIB, mark - (int64_t)TEST_MIN_US, 1000u, 1u, RUN_DISK_STATE_WHOLE};
    test_row_cfg r1_recent = {24u, 80u * TEST_GIB, 1u * TEST_GIB, mark + 1, 1000u, 1u, RUN_DISK_STATE_WHOLE};
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(40) * TEST_GIB, TEST_EPOCH);
    test_add_root(1u, "/fake/r1", UINT64_C(30) * TEST_GIB, TEST_EPOCH);
    test_set_mark(0u, UINT64_C(52) * TEST_GIB, UINT64_C(40) * TEST_GIB, mark);
    test_set_mark(1u, UINT64_C(50) * TEST_GIB, UINT64_C(30) * TEST_GIB, mark);
    test_put_row(&r0_row);
    test_put_row(&r1_big_size);
    test_put_row(&r1_small_size);
    test_put_row(&r1_big_diff);
    test_put_row(&r1_recent);
}

static void test_hurry_pick_and_order(ctest_t *test) {
    int64_t mark = TEST_EPOCH + (int64_t)(2u * TEST_DAY_US);
    int64_t now = mark + (int64_t)(20u * TEST_MIN_US);
    uint32_t now_count = 0u;
    test_seed_hurry_case(mark);
    CHECK(test, test_run_write(test, now, 0));
    CHECK_EQ_U64(test, test_plan.hurry, 1u);
    CHECK_EQ_U64(test, test_plan.root, 1u);
    CHECK(test, test_parse_list(test, 3u, &now_count));
    CHECK_EQ_U64(test, now_count, 3u);
    CHECK_EQ_U64(test, test_parsed.items[0].number, 23u);
    CHECK_EQ_U64(test, test_parsed.items[1].number, 21u);
    CHECK_EQ_U64(test, test_parsed.items[2].number, 22u);
    CHECK_EQ_U64(test, test_parsed.items[0].root, 1u);
    CHECK_EQ_U64(test, test_parsed.items[1].root, 1u);
    CHECK_EQ_U64(test, test_parsed.items[2].root, 1u);
}

static void test_hurry_all_read_falls_back(ctest_t *test) {
    int64_t mark = TEST_EPOCH + (int64_t)(2u * TEST_DAY_US);
    int64_t now = mark + (int64_t)(20u * TEST_MIN_US);
    uint32_t now_count = 0u;
    test_row_cfg r0_fresh = {31u, 10u * TEST_GIB, 5u * TEST_GIB, mark + 1, 1000u, 0u, RUN_DISK_STATE_WHOLE};
    test_row_cfg r1_due = {32u, 2u * TEST_GIB, 2u * TEST_GIB, TEST_EPOCH, 1000u, 1u, RUN_DISK_STATE_WHOLE};
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(30) * TEST_GIB, TEST_EPOCH);
    test_add_root(1u, "/fake/r1", UINT64_C(80) * TEST_GIB, TEST_EPOCH);
    test_set_mark(0u, UINT64_C(50) * TEST_GIB, UINT64_C(30) * TEST_GIB, mark);
    test_set_mark(1u, UINT64_C(80) * TEST_GIB, UINT64_C(80) * TEST_GIB, mark);
    test_put_row(&r0_fresh);
    test_put_row(&r1_due);
    CHECK(test, test_run_write(test, now, 0));
    CHECK_EQ_U64(test, test_plan.hurry, 0u);
    CHECK(test, test_parse_list(test, 1u, &now_count));
    CHECK_EQ_U64(test, now_count, 0u);
    CHECK_EQ_U64(test, test_parsed.items[0].number, 32u);
}

static void test_hurry_130_folders_case(ctest_t *test) {
    int64_t now = TEST_EPOCH + (int64_t)(UINT64_C(3) * TEST_DAY_US);
    int64_t yesterday = now - (int64_t)TEST_DAY_US;
    int64_t mark = now - (int64_t)(UINT64_C(40) * TEST_MIN_US);
    uint32_t idx;
    uint32_t now_count = 0u;
    disk_book_init(&test_book);
    test_add_root(0u, "/fake/r0", UINT64_C(40) * TEST_GIB, TEST_EPOCH);
    test_set_mark(0u, UINT64_C(63) * TEST_GIB, UINT64_C(40) * TEST_GIB, mark);
    for (idx = 0u; idx < 130u; idx++) {
        uint64_t bytes = idx == 77u ? UINT64_C(112) * TEST_GIB : UINT64_C(10) * TEST_GIB;
        uint64_t base = idx == 77u ? UINT64_C(109) * TEST_GIB : UINT64_C(10) * TEST_GIB;
        test_row_cfg cfg = {1000u + idx, bytes, base, yesterday, 2000u, 0u, RUN_DISK_STATE_WHOLE};
        test_put_row(&cfg);
    }
    CHECK(test, test_run_write(test, now, 0));
    CHECK_EQ_U64(test, test_plan.hurry, 1u);
    CHECK_EQ_U64(test, test_plan.root, 0u);
    CHECK_EQ_U64(test, test_plan.items, 8u);
    CHECK(test, test_parse_list(test, 8u, &now_count));
    CHECK_EQ_U64(test, now_count, 8u);
    CHECK_EQ_U64(test, test_parsed.items[0].number, 1077u);
}

static void test_missing_parts(ctest_t *test) {
    disk_look_ask ask = {.book = &test_book, .room = test_due_buf, .now_us = TEST_EPOCH};
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    CHECK(test, !disk_look_write(NULL, &test_buf, &test_plan));
    CHECK(test, !disk_look_write(&ask, NULL, &test_plan));
    CHECK(test, !disk_look_write(&ask, &test_buf, NULL));
    ask.room = NULL;
    CHECK(test, !disk_look_write(&ask, &test_buf, &test_plan));
    ask = (disk_look_ask){.room = test_due_buf, .now_us = TEST_EPOCH};
    CHECK(test, !disk_look_write(&ask, &test_buf, &test_plan));
    CHECK_EQ_U64(test, core_buf_len(&test_buf), 0u);
}

static void test_room_for_the_longest(ctest_t *test) {
    disk_look_ask ask = {.book = &test_book, .room = test_due_buf, .now_us = TEST_EPOCH};
    CHECK(test, 32u * sizeof "7-ffffffffffffffff-1800-now" <= DISK_LOOK_TEXT_MAX);
    disk_book_init(&test_book);
    (void)memset(test_room, 'X', sizeof test_room);
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room - 1u));
    CHECK(test, !disk_look_write(&ask, &test_buf, &test_plan));
    CHECK_EQ_U64(test, core_buf_len(&test_buf), 0u);
    CHECK(test, test_room[1] == 'X');
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    CHECK(test, disk_look_write(&ask, &test_buf, &test_plan));
    CHECK(test, !disk_look_write(&ask, &test_buf, &test_plan));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), "none");
}

CTEST_SUITE("disk_look",
            {"empty_and_forty_whole", test_empty_and_forty_whole},
            {"limits_rules", test_limits_rules},
            {"skip_and_first_full", test_skip_and_first_full},
            {"overdue_now_flags", test_overdue_now_flags},
            {"fell_boundaries", test_fell_boundaries},
            {"hurry_pick_and_order", test_hurry_pick_and_order},
            {"hurry_all_read_falls_back", test_hurry_all_read_falls_back},
            {"hurry_130_folders_case", test_hurry_130_folders_case},
            {"room_for_the_longest", test_room_for_the_longest},
            {"missing_parts", test_missing_parts})
