#include <errno.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/drv/boxuse/tests/boxusekit.h"

enum { ROOM = 4096 };

static char text[ROOM];

static const boxuse_figures *report_of(const char *disks) {
    boxusekit_put_group("io.stat", disks);
    return boxusekit_report();
}

static void expect_disk(ctest_t *test, const boxuse_figures *got, uint32_t operations, uint32_t size_kib) {
    CHECK_EQ_U64(test, got->disk_operations, operations);
    CHECK_EQ_U64(test, got->disk_kib, size_kib);
}

static void t_two_layers_of_one_disk_count_once(ctest_t *test) {
    boxusekit_fresh();
    boxusekit_put("/sys/dev/block/253:0/uevent", "DEVNAME=dm-0\n");
    boxusekit_put("/sys/dev/block/7:0/uevent", "");
    CHECK(test, boxusekit_begin() != NULL);
    expect_disk(test, report_of("253:0 rbytes=4096 wbytes=8192 rios=1 wios=2 dbytes=0 dios=0\n"
                                "259:0 rbytes=4096 wbytes=8192 rios=1 wios=2 dbytes=0 dios=0\n"
                                "7:0 rbytes=4096 wbytes=0 rios=1 wios=0 dbytes=0 dios=0\n7:1 \n"),
                3, 12);
}

static void t_two_disks_are_added(ctest_t *test) {
    boxusekit_fresh();
    CHECK(test, boxusekit_begin() != NULL);
    expect_disk(test, report_of("259:0 rbytes=4096 wbytes=8192 rios=1 wios=2\n259:7 rbytes=1024 wbytes=0 rios=5 wios=0\n"), 8, 13);
}

static void t_disks_with_the_same_second_number_are_two(ctest_t *test) {
    boxusekit_fresh();
    boxusekit_put("/sys/dev/block/8:0/device/uevent", "");
    boxusekit_put_group("io.stat", "259:0 rbytes=1024 wbytes=0 rios=1 wios=0\n8:0 rbytes=4096 wbytes=0 rios=10 wios=0\n");
    CHECK(test, boxusekit_begin() != NULL);
    expect_disk(test, report_of("259:0 rbytes=2048 wbytes=0 rios=3 wios=0\n8:0 rbytes=7168 wbytes=0 rios=15 wios=0\n"), 7, 4);
}

static void t_a_box_that_never_touched_a_disk_used_none(ctest_t *test) {
    boxusekit_fresh();
    CHECK(test, boxusekit_begin() != NULL);
    expect_disk(test, report_of(""), 0, 0);
}

static void t_a_device_that_cannot_be_judged_is_unknown(ctest_t *test) {
    boxusekit_fresh();
    CHECK(test, boxusekit_begin() != NULL);
    expect_disk(test, report_of("259:0 rbytes=4096 wbytes=0 rios=1 wios=0\n253:0 rbytes=4096 wbytes=0 rios=1 wios=0\n"), BOXUSE_UNKNOWN,
                BOXUSE_UNKNOWN);
    boxusekit_put("/sys/dev/block/253:0/uevent", "");
    boxusekit_refuse("/sys/dev/block/253:0/device/uevent", -EACCES);
    expect_disk(test, report_of("253:0 rbytes=4096 wbytes=0 rios=1 wios=0\n"), BOXUSE_UNKNOWN, BOXUSE_UNKNOWN);
}

static void t_a_disk_that_went_away_is_unknown(ctest_t *test) {
    boxusekit_fresh();
    boxusekit_put_group("io.stat", "259:0 rbytes=4096 wbytes=0 rios=1 wios=0\n");
    CHECK(test, boxusekit_begin() != NULL);
    expect_disk(test, report_of("259:7 rbytes=4096 wbytes=0 rios=1 wios=0\n"), BOXUSE_UNKNOWN, BOXUSE_UNKNOWN);
    expect_disk(test, report_of("259:7 rbytes=4096 wbytes=0 rios=1 wios=0\n259:0 rbytes=5120 wbytes=0 rios=2 wios=0\n"), 2, 5);
}

static void t_a_broken_row_is_unknown(ctest_t *test) {
    boxusekit_fresh();
    CHECK(test, boxusekit_begin() != NULL);
    expect_disk(test, report_of("259:0 rbytes=4096 wbytes=0 rios=1 wios=0\n259:7 rbytes=4096\n"), BOXUSE_UNKNOWN, BOXUSE_UNKNOWN);
    expect_disk(test, report_of("259:0 rbytes=18446744073709551615 wbytes=1 rios=1 wios=0\n"), 1, BOXUSE_UNKNOWN);
    expect_disk(test, report_of("259:0 rbytes=1 wbytes=1 rios=18446744073709551615 wios=1\n"), BOXUSE_UNKNOWN, 1);
}

static void put_disks(uint32_t count) {
    int used = 0;
    for (uint32_t disk = 0; disk < count; disk++) {
        used += snprintf(text + used, sizeof text - (size_t)used, "259:%u rbytes=1024 wbytes=0 rios=1 wios=0\n", disk);
    }
    boxusekit_put_group("io.stat", text);
}

static int64_t read_with_every_disk(void *ctx, const char *path, char *bytes, size_t capacity) {
    unsigned disk = 0;
    int end = 0;
    if (sscanf(path, "/sys/dev/block/259:%u/device/uevent%n", &disk, &end) == 1 && path[end] == '\0') {
        return 0;
    }
    return boxusekit_sys.read(ctx, path, bytes, capacity);
}

static void t_more_disks_than_there_is_room_for_are_unknown(ctest_t *test) {
    static const boxuse_sys sys = {read_with_every_disk};
    static boxuse use;
    boxuse_config config = boxusekit_config();
    boxuse_figures got;
    config.sys = &sys;
    boxusekit_fresh();
    CHECK(test, boxuse_begin(&use, &config));
    put_disks(BOXUSE_DISKS);
    boxuse_report(&use, 1, 1, &got);
    expect_disk(test, &got, BOXUSE_DISKS, BOXUSE_DISKS);
    put_disks(BOXUSE_DISKS + 1);
    boxuse_report(&use, 1, 1, &got);
    expect_disk(test, &got, BOXUSE_UNKNOWN, BOXUSE_UNKNOWN);
}

CTEST_SUITE("boxuse_disk",
            {"two_layers_of_one_disk_count_once", t_two_layers_of_one_disk_count_once},
            {"two_disks_are_added", t_two_disks_are_added},
            {"disks_with_the_same_second_number_are_two", t_disks_with_the_same_second_number_are_two},
            {"a_box_that_never_touched_a_disk_used_none", t_a_box_that_never_touched_a_disk_used_none},
            {"a_device_that_cannot_be_judged_is_unknown", t_a_device_that_cannot_be_judged_is_unknown},
            {"a_disk_that_went_away_is_unknown", t_a_disk_that_went_away_is_unknown},
            {"a_broken_row_is_unknown", t_a_broken_row_is_unknown},
            {"more_disks_than_there_is_room_for_are_unknown", t_more_disks_than_there_is_room_for_are_unknown})
