#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwprint.h"
#include "tools/hwmeter/tests/hwtree.h"

enum { TEST_STARTED_MS = 7300, TEST_LINES = 16, TEST_WORDS = 5, TEST_UTC_MS = 1000000 };

typedef struct test_world {
    int64_t steady_ms;
    int64_t late_ms;
    int64_t stop_ms;
    uint32_t late_wait;
    uint32_t waits;
    uint32_t writes;
    uint32_t writes_allowed;
    uint32_t complaints;
    char complaint[128];
    char written[TEST_LINES][HWLINE_LONGEST];
} test_world;

static test_world world;
static hwloop test_loop;
static hwline test_line;
static char test_usage[128];
static char test_words[TEST_WORDS][64];

static bool test_now(void *ctx, hwloop_now *now) {
    (void)ctx;
    *now = (hwloop_now){world.steady_ms, TEST_UTC_MS + world.steady_ms, world.steady_ms * 4};
    return true;
}

static bool test_wait_until(void *ctx, int64_t steady_ms) {
    (void)ctx;
    world.waits++;
    world.steady_ms = steady_ms + (world.waits == world.late_wait ? world.late_ms : 0);
    (void)snprintf(test_usage, sizeof test_usage, "usage_usec %lld\nnr_periods 0\nnr_throttled 0\n", (long long)world.steady_ms * 1500);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", test_usage);
    return true;
}

static bool test_write(void *ctx, core_str_t text) {
    (void)ctx;
    if (world.writes >= world.writes_allowed) {
        return false;
    }
    memcpy(world.written[world.writes], text.ptr, text.len);
    world.writes++;
    return true;
}

static bool test_complain(void *ctx, core_str_t text) {
    (void)ctx;
    (void)snprintf(world.complaint, sizeof world.complaint, "%s", text.ptr);
    world.complaints++;
    return true;
}

static bool test_stopping(void *ctx) {
    (void)ctx;
    return world.steady_ms >= world.stop_ms;
}

static const hwloop_ops test_ops = {test_now, test_wait_until, test_write, test_complain, test_stopping};

static void hwprint_test_begin(void) {
    memset(&world, 0, sizeof world);
    world.steady_ms = TEST_STARTED_MS;
    world.stop_ms = INT64_MAX;
    world.writes_allowed = TEST_LINES;
    memset(&test_loop.heat, 0, sizeof test_loop.heat);
    test_loop.ops = &test_ops;
    test_loop.reader.ops = &hwtree_ops;
    hwtree_host();
}

static int hwprint_test_run(const char *machine, const char *seconds, const char *groups) {
    const char *const words[TEST_WORDS] = {"hwmeter", "print", machine, seconds, groups};
    char *arguments[TEST_WORDS];
    for (size_t index = 0; index < TEST_WORDS; index++) {
        (void)snprintf(test_words[index], sizeof test_words[index], "%s", words[index]);
        arguments[index] = test_words[index];
    }
    return hwprint_main(TEST_WORDS, arguments, &test_loop);
}

static void hwprint_test_line(ctest_t *test, uint32_t index, uint32_t span_ms, int64_t steady_ms) {
    CHECK(test, hwline_read(core_str_from_cstr(world.written[index]), &test_line));
    CHECK_EQ_U64(test, test_line.span_ms, span_ms);
    CHECK_EQ_I64(test, test_line.at_ms, TEST_UTC_MS + steady_ms);
    CHECK_EQ_I64(test, test_line.value[HWLINE_CPU_OURS], 1500);
    CHECK_EQ_I64(test, test_line.value[HWLINE_SELF_CPU_US], 4000);
}

static void hwprint_test_each_second(ctest_t *test) {
    hwprint_test_begin();
    CHECK_EQ_I64(test, hwprint_test_run("box-1", "3", "/work/box"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.writes, 4);
    CHECK(test, strncmp(world.written[0], "at_ms,span_ms,", 14) == 0);
    hwprint_test_line(test, 1, 1000, 9000);
    hwprint_test_line(test, 2, 1000, 10000);
    hwprint_test_line(test, 3, 1000, 11000);
    CHECK_EQ_U64(test, test_line.seen, 1);
    CHECK_EQ_I64(test, test_line.value[HWLINE_LOST], 0);
    CHECK_EQ_MEM(test, test_line.machine, test_line.machine_len, "box-1", 5);
    CHECK_EQ_U64(test, world.complaints, 0);
}

static void hwprint_test_late_wake(ctest_t *test) {
    hwprint_test_begin();
    world.late_wait = 2;
    world.late_ms = 2200;
    CHECK_EQ_I64(test, hwprint_test_run("box-1", "3", "/work/box"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.writes, 2);
    hwprint_test_line(test, 1, 3200, 11200);
    hwprint_test_begin();
    world.late_wait = 2;
    world.late_ms = 3200;
    CHECK_EQ_I64(test, hwprint_test_run("box-1", "5", "/work/box"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.writes, 3);
    hwprint_test_line(test, 1, 4200, 12200);
    hwprint_test_line(test, 2, 800, 13000);
}

static void hwprint_test_refused(ctest_t *test, int code, const char *said) {
    CHECK_EQ_I64(test, code, HWPRINT_REFUSED);
    CHECK_EQ_U64(test, world.writes, 0);
    CHECK_EQ_U64(test, world.complaints, 1);
    CHECK(test, strstr(world.complaint, said) != NULL);
    CHECK(test, strchr(world.complaint, '\n') == world.complaint + strlen(world.complaint) - 1);
}

static void hwprint_test_inside(ctest_t *test) {
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_test_run("box-1", "1", "/work,/work/box"), "inside another");
}

static void hwprint_test_bad_arguments(ctest_t *test) {
    static char program[] = "hwmeter";
    static char print[] = "print";
    char *few[] = {program, print};
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_main(2, few, &test_loop), "usage: hwmeter print");
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_test_run("Box", "1", "/work/box"), "MACHINE");
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_test_run("", "1", "/work/box"), "MACHINE");
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_test_run("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "1", "/work/box"), "MACHINE");
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_test_run("box", "-1", "/work/box"), "SECONDS");
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_test_run("box", "1", "work"), "a group is a path");
    hwprint_test_begin();
    hwprint_test_refused(test, hwprint_test_run("box", "1", "/a,/b,/c,/d,/e"), "at most four");
    hwprint_test_begin();
    hwtree_drop("/proc/self/cgroup");
    hwprint_test_refused(test, hwprint_test_run("box", "1", "/work/box"), "own group");
}

static void hwprint_test_output_fails(ctest_t *test) {
    hwprint_test_begin();
    world.writes_allowed = 3;
    CHECK_EQ_I64(test, hwprint_test_run("box-1", "0", "/work/box"), HWPRINT_BROKEN);
    CHECK_EQ_U64(test, world.writes, 3);
    CHECK_EQ_U64(test, world.complaints, 1);
}

static int hwprint_test_folders(int count, char *first, char *second) {
    static char hwmeter[] = "hwmeter";
    static char print[] = "print";
    static char machine[] = "box";
    static char seconds[] = "1";
    static char groups[] = "/work/box";
    char *arguments[] = {hwmeter, print, machine, seconds, groups, first, second, first};
    hwprint_test_begin();
    hwtree_put("/proc/diskstats", "8 0 sda 1 0 2 3 4 0 5 6 0 7 0\n");
    hwtree_put("/sys/dev/block/8:0/device/uevent", "MAJOR=8\n");
    hwtree_put("/sys/dev/block/8:0/device/hwmon/hwmon1/temp1_input", "31000\n");
    hwtree_put("/sys/class/hwmon/hwmon0/name", "coretemp\n");
    hwtree_put("/sys/class/hwmon/hwmon0/temp1_input", "62000\n");
    hwtree_put("/proc/net/dev", "eth0: 1 1 0 0 0 0 0 0 1 1 0 0 0 0 0 0\n");
    hwtree_put("/sys/class/net/eth0/speed", "1000\n");
    hwtree_space("/first", (hwspace){1000, 400, {8, 0}});
    hwtree_space("/second", (hwspace){2000, 500, {0, 9}});
    return hwprint_main(count, arguments, &test_loop);
}

static void hwprint_test_watched(ctest_t *test) {
    static char first[] = "/first";
    static char second[] = "/second";
    static char missing[] = "/missing";
    CHECK_EQ_I64(test, hwprint_test_folders(7, first, second), HWPRINT_DONE);
    hwprint_test_line(test, 1, 1000, 9000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_FREE_KIB], 400);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_BUSY], 0);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_HEAT], 31);
    CHECK_EQ_I64(test, test_line.value[HWLINE_CPU_HEAT], 62);
    CHECK_EQ_I64(test, test_line.value[HWLINE_NET_SIZE_KIB], 122070);
    CHECK_EQ_I64(test, test_line.value[HWLINE_NET_OUT_KIB], 0);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK1_FREE_KIB], 500);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK1_BUSY], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_OPS], 0);
    CHECK_EQ_I64(test, hwprint_test_folders(5, first, second), HWPRINT_DONE);
    hwprint_test_line(test, 1, 1000, 9000);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_FREE_KIB], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_line.value[HWLINE_WRITE_OPS], 0);
    hwprint_test_refused(test, hwprint_test_folders(6, missing, second), "FOLDER");
    hwprint_test_refused(test, hwprint_test_folders(8, first, second), "usage: hwmeter print");
}

static void hwprint_test_stopped(ctest_t *test) {
    hwprint_test_begin();
    world.stop_ms = 11000;
    CHECK_EQ_I64(test, hwprint_test_run("box-1", "0", "/work/box"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.writes, 3);
    hwprint_test_line(test, 2, 1000, 10000);
}

CTEST_SUITE(
    "hwprint",
    {"each_second", hwprint_test_each_second},
    {"late_wake", hwprint_test_late_wake},
    {"inside", hwprint_test_inside},
    {"bad_arguments", hwprint_test_bad_arguments},
    {"output_fails", hwprint_test_output_fails},
    {"watched", hwprint_test_watched},
    {"stopped", hwprint_test_stopped})
