#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwdisk.h"
#include "tools/hwmeter/tests/hwtree.h"

enum { TEST_ROWS = 7, TEST_MANY = HWDISK_MAX + 1 };
enum { TEST_WHOLE = 0, TEST_PART, TEST_SECOND, TEST_SECOND_PART, TEST_MAPPED, TEST_LOOP, TEST_ZRAM };

typedef struct test_row {
    uint32_t major;
    uint32_t minor;
    const char *name;
    uint32_t read_ops;
    uint32_t read_sectors;
    uint32_t write_ops;
    uint32_t write_sectors;
    uint32_t write_ms;
    uint32_t busy_ms;
} test_row;

static const test_row test_first_rows[TEST_ROWS] = {
    [TEST_WHOLE] = {259, 0, "nvme0n1", 100, 2000, 200, 4000, 50, 500},
    [TEST_PART] = {259, 1, "nvme0n1p1", 100, 2000, 200, 4000, 50, 500},
    [TEST_SECOND] = {8, 0, "sda", 10, 80, 20, 160, 5, 50},
    [TEST_SECOND_PART] = {8, 1, "sda1", 10, 80, 20, 160, 5, 50},
    [TEST_MAPPED] = {253, 0, "dm-0", 7, 70, 9, 90, 3, 30},
    [TEST_LOOP] = {7, 0, "loop0", 5, 50, 0, 0, 0, 1},
    [TEST_ZRAM] = {252, 0, "zram0", 6, 60, 6, 60, 0, 1},
};

static test_row test_rows[TEST_ROWS];
static char test_stats[2][8192];
static uint32_t test_turn;
static hwread test_reader = {.ops = &hwtree_ops};
static hwlevel_set test_set;
static hwdisk_folders test_folders;
static hwdisk_shot test_before;
static hwdisk_shot test_after;
static hwline test_line;

static void hwdisk_test_stats(void) {
    char *text = test_stats[test_turn];
    size_t length = 0;
    test_turn = 1u - test_turn;
    for (size_t index = 0; index < TEST_ROWS; index++) {
        const test_row *row = &test_rows[index];
        if (row->name != NULL) {
            length += (size_t)snprintf(text + length, sizeof test_stats[0] - length, "%4u %7u %s %u 0 %u 0 %u 0 %u %u 0 %u 0 0 0 0 0 0 0\n",
                                       row->major, row->minor, row->name, row->read_ops, row->read_sectors, row->write_ops, row->write_sectors,
                                       row->write_ms, row->busy_ms);
        }
    }
    hwtree_put("/proc/diskstats", text);
}

static void hwdisk_test_shot(void) {
    hwdisk_read(&test_reader, &test_set, &test_folders, &test_after);
}

static void hwdisk_test_open(ctest_t *test, const char *given, const char *first, const char *second) {
    hwtree_host();
    memcpy(test_rows, test_first_rows, sizeof test_rows);
    hwtree_put("/sys/dev/block/259:0/device/uevent", "MAJOR=259\n");
    hwtree_put("/sys/dev/block/8:0/device/uevent", "MAJOR=8\n");
    hwtree_put("/sys/dev/block/259:1/partition", "1\n");
    hwtree_put("/sys/dev/block/259:1/../dev", "259:0\n");
    hwtree_put("/sys/dev/block/8:1/partition", "1\n");
    hwtree_put("/sys/dev/block/8:1/../dev", "8:0\n");
    hwtree_put("/sys/fs/cgroup/work/box/io.stat", "259:0 rbytes=0 wbytes=1048576 rios=0 wios=10 dbytes=0 dios=0\n");
    hwtree_space("/on/part", (hwspace){1000, 400, {259, 1}});
    hwtree_space("/on/mapped", (hwspace){2000, 500, {253, 0}});
    hwtree_space("/on/overlay", (hwspace){3000, 600, {0, 61}});
    test_folders = (hwdisk_folders){{first, second}, second == NULL ? 1u : 2u};
    CHECK_EQ_I64(test, hwread_levels(&test_reader, core_str_from_cstr(given), &test_set), HWLEVEL_OK);
    hwdisk_test_stats();
    hwdisk_test_shot();
}

static void hwdisk_test_next(uint32_t span_ms) {
    memcpy(&test_before, &test_after, sizeof test_before);
    hwdisk_test_shot();
    memset(test_line.value, UINT8_MAX, sizeof test_line.value);
    test_line.span_ms = span_ms;
    hwdisk_fill(&test_before, &test_after, &test_line);
}

static void hwdisk_test_values(ctest_t *test, hwline_column first, const int64_t *expected, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, test_line.value[(size_t)first + index], expected[index]);
    }
}

static void hwdisk_test_grow(size_t place, uint32_t operations, uint32_t sectors) {
    test_rows[place].read_ops += operations;
    test_rows[place].write_ops += 2u * operations;
    test_rows[place].read_sectors += sectors;
    test_rows[place].write_sectors += 3u * sectors;
}

static void hwdisk_test_once(ctest_t *test) {
    hwdisk_test_open(test, "/work/box", "/on/part", NULL);
    for (size_t place = 0; place < TEST_ROWS; place++) {
        hwdisk_test_grow(place, 100, 4096);
    }
    hwdisk_test_stats();
    hwtree_put("/sys/fs/cgroup/work/box/io.stat", "253:0 rbytes=9999999 wbytes=9999999 rios=99 wios=99\n"
                                                  "259:0 rbytes=1024000 wbytes=2072576 rios=50 wios=60 dbytes=0 dios=0\n");
    hwdisk_test_next(2000);
    hwdisk_test_values(test, HWLINE_READ_OPS, (const int64_t[]){100, 25, 200, 25, 2048, 500, 6144, 500}, 8);
}

static void hwdisk_test_folders(ctest_t *test) {
    hwdisk_test_open(test, "/work/box", "/on/part", "/on/mapped");
    hwdisk_test_grow(TEST_WHOLE, 100, 2048);
    test_rows[TEST_WHOLE].write_ms += 30;
    test_rows[TEST_WHOLE].busy_ms += 250;
    hwdisk_test_grow(TEST_PART, 1, 2);
    hwdisk_test_grow(TEST_MAPPED, 50, 1024);
    test_rows[TEST_MAPPED].write_ms += 1000;
    test_rows[TEST_MAPPED].busy_ms += 5000;
    hwdisk_test_stats();
    hwdisk_test_next(1000);
    hwdisk_test_values(test, HWLINE_DISK0_SIZE_KIB, (const int64_t[]){1000, 400, 250, 150, 1024, 3072, HWLINE_UNKNOWN}, 7);
    hwdisk_test_values(test, HWLINE_DISK1_SIZE_KIB, (const int64_t[]){2000, 500, 1000, 10000, 512, 1536, HWLINE_UNKNOWN}, 7);
    hwdisk_test_next(1000);
    hwdisk_test_values(test, HWLINE_DISK0_SIZE_KIB, (const int64_t[]){1000, 400, 0, HWLINE_UNKNOWN, 0, 0, HWLINE_UNKNOWN}, 7);
}

static void hwdisk_test_overlay(ctest_t *test) {
    const int64_t nothing[] = {HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN};
    hwdisk_test_open(test, "/work/box", "/on/overlay", "/not/there");
    hwdisk_test_next(1000);
    hwdisk_test_values(test, HWLINE_DISK0_SIZE_KIB, (const int64_t[]){3000, 600, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN}, 6);
    hwdisk_test_values(test, HWLINE_DISK1_SIZE_KIB, nothing, 7);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], 0);
    hwdisk_test_open(test, "/work/box", "/on/part", NULL);
    hwtree_put("/sys/dev/block/259:1/../dev", "259:");
    hwdisk_test_shot();
    hwdisk_test_next(1000);
    hwdisk_test_values(test, HWLINE_DISK0_SIZE_KIB, (const int64_t[]){1000, 400, HWLINE_UNKNOWN}, 3);
    hwdisk_test_values(test, HWLINE_DISK1_SIZE_KIB, nothing, 7);
}

static void hwdisk_test_wait_wraps(ctest_t *test) {
    hwdisk_test_open(test, "/work/box", "/on/part", NULL);
    test_rows[TEST_WHOLE].write_ms = UINT32_MAX - 9u;
    test_rows[TEST_WHOLE].busy_ms = UINT32_MAX - 99u;
    hwdisk_test_stats();
    hwdisk_test_shot();
    test_rows[TEST_WHOLE].write_ms = 20;
    test_rows[TEST_WHOLE].busy_ms = 100;
    test_rows[TEST_WHOLE].write_ops += 10;
    hwdisk_test_stats();
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_WRITE_WAIT_US], 3000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_BUSY], 200);
}

static void hwdisk_test_one_group_without(ctest_t *test) {
    hwdisk_test_open(test, "/work/box", "/on/part", NULL);
    hwtree_put("/sys/fs/cgroup/work/other/cgroup.controllers", "cpu\n");
    CHECK_EQ_I64(test, hwread_levels(&test_reader, core_str_from_cstr("/work/box,/work/other"), &test_set), HWLEVEL_OK);
    hwdisk_test_shot();
    hwdisk_test_grow(TEST_WHOLE, 10, 2048);
    hwdisk_test_stats();
    hwtree_put("/sys/fs/cgroup/work/box/io.stat", "259:0 rbytes=0 wbytes=2097152 rios=0 wios=20\n");
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], 3072);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB_OURS], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_line.value[HWLINE_READ_OPS_OURS], HWLINE_UNKNOWN);
    hwtree_put("/sys/fs/cgroup/work/other/io.stat", "");
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB_OURS], HWLINE_UNKNOWN);
    hwtree_put("/sys/fs/cgroup/work/other/io.stat", "8:0 rbytes=0 wbytes=1048576 rios=0 wios=1\n");
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB_OURS], 1024);
    hwtree_put("/sys/fs/cgroup/work/box/io.stat", "259:0 rbytes=0 wbytes=4096 rios=0 wios=1\n");
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB_OURS], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], 0);
}

static void hwdisk_test_nothing_known(ctest_t *test) {
    for (uint32_t column = HWLINE_READ_OPS; column <= HWLINE_WRITE_KIB_OURS; column++) {
        CHECK_EQ_I64(test, test_line.value[column], HWLINE_UNKNOWN);
    }
}

static void hwdisk_test_other_disk(ctest_t *test) {
    hwdisk_test_open(test, "/work/box", "/on/part", NULL);
    test_rows[TEST_SECOND].name = NULL;
    hwdisk_test_stats();
    hwdisk_test_next(1000);
    hwdisk_test_nothing_known(test);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_BUSY], 0);
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], 0);
    test_rows[TEST_WHOLE].name = "nvme7n1";
    hwdisk_test_grow(TEST_WHOLE, 1000000, 100000000);
    hwdisk_test_stats();
    hwdisk_test_next(1000);
    hwdisk_test_nothing_known(test);
    hwdisk_test_values(test, HWLINE_DISK0_SIZE_KIB, (const int64_t[]){1000, 400, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN}, 6);
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], 0);
    test_rows[TEST_WHOLE].write_ops = 1;
    hwdisk_test_stats();
    hwdisk_test_next(1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_BUSY], HWLINE_UNKNOWN);
}

static void hwdisk_test_unreadable(ctest_t *test) {
    hwdisk_test_open(test, "/work/box", "/on/part", NULL);
    hwtree_cut("/proc/diskstats", strlen(test_stats[1u - test_turn]) - 3u);
    hwdisk_test_shot();
    hwdisk_test_next(1000);
    hwdisk_test_nothing_known(test);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_BUSY], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_FREE_KIB], 400);
    hwtree_fail("/proc/diskstats", EACCES);
    hwdisk_test_next(1000);
    hwdisk_test_next(1000);
    hwdisk_test_nothing_known(test);
}

static void hwdisk_test_too_many(ctest_t *test) {
    static char paths[TEST_MANY][64];
    static char stats[TEST_MANY * 64];
    size_t length = 0;
    hwdisk_test_open(test, "/work/box", "/on/part", NULL);
    for (uint32_t index = 0; index < TEST_MANY; index++) {
        (void)snprintf(paths[index], sizeof paths[index], "/sys/dev/block/9:%u/device/uevent", index);
        hwtree_put(paths[index], "x\n");
        length += (size_t)snprintf(stats + length, sizeof stats - length, "9 %u d%u 1 0 1 0 1 0 1 1 0 1 0\n", index, index);
        if (index + 2u >= TEST_MANY) {
            hwtree_put("/proc/diskstats", stats);
            hwdisk_test_shot();
            hwdisk_test_next(1000);
            CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], index < HWDISK_MAX ? 0 : HWLINE_UNKNOWN);
        }
    }
}

static void hwdisk_test_counters_alone(ctest_t *test) {
    hwdisk_test_open(test, "/work/box", "/on/part", "/not/there");
    memcpy(&test_before, &test_after, sizeof test_before);
    hwtree_space("/on/part", (hwspace){9000, 8000, {259, 1}});
    hwtree_space("/not/there", (hwspace){5000, 4000, {8, 0}});
    hwdisk_test_grow(TEST_WHOLE, 10, 2048);
    hwdisk_test_stats();
    hwdisk_read_counters(&test_reader, &test_set, &test_before, &test_after);
    memset(test_line.value, UINT8_MAX, sizeof test_line.value);
    test_line.span_ms = 1000;
    hwdisk_fill(&test_before, &test_after, &test_line);
    CHECK(test, test_after.folder[0].has_space);
    CHECK(test, !test_after.folder[1].has_space);
    CHECK(test, test_after.folder[0].has_disk);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_SIZE_KIB], 1000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_FREE_KIB], 400);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK1_SIZE_KIB], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_KIB], 3072);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_WRITE_KIB], 3072);
}

CTEST_SUITE(
    "hwdisk",
    {"once", hwdisk_test_once},
    {"folders", hwdisk_test_folders},
    {"overlay", hwdisk_test_overlay},
    {"wait_wraps", hwdisk_test_wait_wraps},
    {"one_group_without_io_stat", hwdisk_test_one_group_without},
    {"other_disk", hwdisk_test_other_disk},
    {"unreadable", hwdisk_test_unreadable},
    {"too_many", hwdisk_test_too_many},
    {"counters_alone_keep_the_space", hwdisk_test_counters_alone})
