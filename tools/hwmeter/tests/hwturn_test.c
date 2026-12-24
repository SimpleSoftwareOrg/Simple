#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwturn.h"
#include "tools/hwmeter/tests/hwtree.h"

static hwlevel_set test_set;
static hwread test_reader = {.ops = &hwtree_ops};
static hwshot test_before;
static hwshot test_after;
static hwline test_line;
static char test_stat[2][4096];

static void hwturn_test_open(ctest_t *test, const char *given) {
    CHECK_EQ_I64(test, hwread_levels(&test_reader, core_str_from_cstr(given), &test_set), HWLEVEL_OK);
    hwread_shot(&test_reader, &test_set, &test_after);
}

static void hwturn_test_next(ctest_t *test, uint32_t span_ms) {
    memcpy(&test_before, &test_after, sizeof test_before);
    hwread_shot(&test_reader, &test_set, &test_after);
    test_line.span_ms = span_ms;
    CHECK(test, hwturn_fill(&test_before, &test_after, &test_line));
}

static void hwturn_test_value(ctest_t *test, hwline_column column, int64_t expected) {
    CHECK_EQ_I64(test, test_line.value[column], expected);
}

static void hwturn_test_dimension(ctest_t *test, hwline_column size, const int64_t *expected) {
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_I64(test, test_line.value[size + index], expected[index]);
    }
}

static void hwturn_test_threads(uint32_t which, uint32_t threads, uint32_t busy) {
    char *text = test_stat[which];
    int length = snprintf(text, sizeof test_stat[0], "cpu  %u 0 0 0 0 0 0 0 0 0\n", threads * busy);
    for (uint32_t cpu = 0; cpu < threads; cpu++) {
        length += snprintf(text + length, sizeof test_stat[0] - (size_t)length, "cpu%u %u 0 0 0 0 0 0 0 0 0\n", cpu, busy);
    }
    (void)snprintf(text + length, sizeof test_stat[0] - (size_t)length, "intr 1\n");
    hwtree_put("/proc/stat", text);
}

static void hwturn_test_container(ctest_t *test) {
    hwtree_container();
    hwtree_put("/sys/fs/cgroup/cpu.max", "400000 100000\n");
    hwturn_test_threads(0, 32, 100);
    hwturn_test_open(test, "/");
    hwturn_test_threads(1, 32, 125);
    hwtree_put("/sys/fs/cgroup/cpu.stat", "usage_usec 8500000\nnr_periods 110\nnr_throttled 25\n");
    hwturn_test_next(test, 1000);
    hwturn_test_dimension(test, HWLINE_CPU_SIZE, (const int64_t[]){4000, 1500, 0, 2500});
    hwturn_test_dimension(test, HWLINE_MEM_SIZE, (const int64_t[]){3145728, 843776, 0, 2301952});
    hwturn_test_dimension(test, HWLINE_SWAP_SIZE, (const int64_t[]){0, 0, 0, 0});
    hwturn_test_value(test, HWLINE_CPU_OURS_LIMIT, 4000);
    hwturn_test_value(test, HWLINE_MEM_OURS_LIMIT, 3145728);
    hwturn_test_value(test, HWLINE_CPU_OURS_HELD, 500);
    hwturn_test_value(test, HWLINE_MEM_CACHE, 204800);
    hwturn_test_value(test, HWLINE_MEM_TMPFS, 102400);
    hwturn_test_value(test, HWLINE_MEM_TMPFS_OURS, 102400);
    hwturn_test_value(test, HWLINE_BENT, 0);
}

static void hwturn_test_host(ctest_t *test) {
    hwtree_host();
    hwturn_test_threads(0, 32, 100);
    hwturn_test_open(test, "/work/box");
    hwturn_test_threads(1, 32, 125);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", "usage_usec 7000000\nnr_periods 0\nnr_throttled 0\n");
    hwtree_put("/proc/pressure/io", "some avg10=0.00 avg60=0.00 avg300=0.00 total=253000\n");
    hwtree_put("/sys/fs/cgroup/work/box/io.pressure", "some avg10=0.00 avg60=0.00 avg300=0.00 total=2000000\n");
    hwturn_test_next(test, 1000);
    hwturn_test_dimension(test, HWLINE_CPU_SIZE, (const int64_t[]){32000, 2000, 6000, 24000});
    hwturn_test_dimension(test, HWLINE_MEM_SIZE, (const int64_t[]){67108864, 16777216, 10331648, 40000000});
    hwturn_test_dimension(test, HWLINE_SWAP_SIZE, (const int64_t[]){33554432, 1024, 553408, 33000000});
    hwturn_test_value(test, HWLINE_CPU_OURS_LIMIT, HWLINE_UNKNOWN);
    hwturn_test_value(test, HWLINE_IO_WAIT, 250);
    hwturn_test_value(test, HWLINE_IO_WAIT_OURS, 1000);
    hwturn_test_value(test, HWLINE_CPU_WAIT, 0);
    hwturn_test_value(test, HWLINE_READ_KIB, HWLINE_UNKNOWN);
}

static void hwturn_test_shared_parent(ctest_t *test) {
    hwtree_host();
    hwtree_put("/sys/fs/cgroup/work/cpu.max", "1600000 100000\n");
    hwtree_put("/sys/fs/cgroup/work/cpu.stat", "usage_usec 0\n");
    hwturn_test_threads(0, 32, 100);
    hwturn_test_open(test, "/work/box");
    hwturn_test_threads(1, 32, 150);
    hwtree_put("/sys/fs/cgroup/work/cpu.stat", "usage_usec 14000000\n");
    hwturn_test_next(test, 1000);
    hwturn_test_dimension(test, HWLINE_CPU_SIZE, (const int64_t[]){16000, 0, 14000, 2000});
}

static void hwturn_test_group_deleted(ctest_t *test) {
    const int64_t unknown[] = {4000, HWLINE_UNKNOWN, HWLINE_UNKNOWN, 4000};
    hwtree_host();
    hwtree_put("/sys/fs/cgroup/else/cgroup.controllers", "cpu\n");
    hwtree_put("/proc/self/cgroup", "0::/else\n");
    hwturn_test_open(test, "/work/box");
    hwturn_test_next(test, 1000);
    hwturn_test_dimension(test, HWLINE_CPU_SIZE, (const int64_t[]){4000, 0, 0, 4000});
    hwtree_drop("/sys/fs/cgroup/work");
    hwturn_test_next(test, 1000);
    hwturn_test_dimension(test, HWLINE_CPU_SIZE, unknown);
    hwturn_test_value(test, HWLINE_MEM_OURS, HWLINE_UNKNOWN);
    hwturn_test_value(test, HWLINE_MEM_OTHERS, HWLINE_UNKNOWN);
    hwturn_test_value(test, HWLINE_MEM_FREE, 40000000);
    hwturn_test_value(test, HWLINE_CPU_WAIT_OURS, HWLINE_UNKNOWN);
}

static void hwturn_test_group_made_again(ctest_t *test) {
    hwtree_host();
    hwturn_test_open(test, "/work/box");
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", "usage_usec 40000\nnr_periods 0\nnr_throttled 0\n");
    hwtree_put("/sys/fs/cgroup/work/box/cpu.pressure", "some avg10=0.00 avg60=0.00 avg300=0.00 total=5\n");
    hwturn_test_next(test, 1000);
    hwturn_test_dimension(test, HWLINE_CPU_SIZE, (const int64_t[]){4000, HWLINE_UNKNOWN, HWLINE_UNKNOWN, 4000});
    hwturn_test_value(test, HWLINE_CPU_WAIT_OURS, HWLINE_UNKNOWN);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", "usage_usec 540000\nnr_periods 0\nnr_throttled 0\n");
    hwturn_test_next(test, 1000);
    hwturn_test_dimension(test, HWLINE_CPU_SIZE, (const int64_t[]){4000, 500, 0, 3500});
    hwturn_test_value(test, HWLINE_CPU_WAIT_OURS, 0);
}

static void hwturn_test_child_held(ctest_t *test) {
    hwtree_host();
    hwtree_put("/sys/fs/cgroup/work/box/child/cpu.stat", "usage_usec 0\nnr_periods 100\nnr_throttled 90\n");
    hwturn_test_open(test, "/work/box");
    hwtree_put("/sys/fs/cgroup/work/box/child/cpu.stat", "usage_usec 0\nnr_periods 110\nnr_throttled 100\n");
    hwturn_test_next(test, 1000);
    hwturn_test_value(test, HWLINE_CPU_OURS_HELD, HWLINE_UNKNOWN);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", "usage_usec 5000000\nnr_periods 10\nnr_throttled 0\n");
    hwturn_test_next(test, 1000);
    hwturn_test_value(test, HWLINE_CPU_OURS_HELD, 0);
}

static void hwturn_test_second_group(const char *usage, const char *waited) {
    hwtree_put("/sys/fs/cgroup/work/other/cgroup.controllers", "cpu memory\n");
    hwtree_put("/sys/fs/cgroup/work/other/cpu.stat", usage);
    hwtree_put("/sys/fs/cgroup/work/other/cpu.pressure", waited);
    hwtree_put("/sys/fs/cgroup/work/other/memory.current", "2097152\n");
    hwtree_put("/sys/fs/cgroup/work/other/memory.stat", "shmem 1048576\ninactive_file 0\nactive_file 1048576\nslab_reclaimable 0\n");
}

static void hwturn_test_two_groups(ctest_t *test) {
    hwtree_host();
    hwtree_put("/sys/fs/cgroup/work/box/cpu.max", "100000 100000\n");
    hwturn_test_second_group("usage_usec 100\nnr_periods 50\nnr_throttled 0\n", "some avg10=0.00 avg60=0.00 avg300=0.00 total=0\n");
    hwturn_test_open(test, "/work/box,/work/other");
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", "usage_usec 5400000\nnr_periods 0\nnr_throttled 0\n");
    hwtree_put("/sys/fs/cgroup/work/box/cpu.pressure", "some avg10=0.00 avg60=0.00 avg300=0.00 total=40100\n");
    hwturn_test_second_group("usage_usec 300100\nnr_periods 60\nnr_throttled 2\n", "some avg10=0.00 avg60=0.00 avg300=0.00 total=70000\n");
    hwturn_test_next(test, 1000);
    hwturn_test_value(test, HWLINE_CPU_OURS, 700);
    hwturn_test_value(test, HWLINE_CPU_OURS_LIMIT, HWLINE_UNKNOWN);
    hwturn_test_value(test, HWLINE_CPU_OURS_HELD, 200);
    hwturn_test_value(test, HWLINE_CPU_WAIT_OURS, 70);
    hwturn_test_value(test, HWLINE_MEM_OURS, 16777216 + 1024);
    hwturn_test_value(test, HWLINE_MEM_TMPFS_OURS, 1024);
    hwturn_test_value(test, HWLINE_SWAP_OURS, HWLINE_UNKNOWN);
    hwtree_drop("/sys/fs/cgroup/work/other/cpu.pressure");
    hwturn_test_next(test, 1000);
    hwturn_test_value(test, HWLINE_CPU_WAIT_OURS, HWLINE_UNKNOWN);
}

static void hwturn_test_threads_changed(ctest_t *test) {
    hwtree_host();
    hwturn_test_threads(0, 4, 100);
    hwturn_test_open(test, "/work/box");
    hwturn_test_threads(1, 8, 90);
    hwturn_test_next(test, 1000);
    hwturn_test_value(test, HWLINE_CPU_SIZE, HWLINE_UNKNOWN);
    hwturn_test_value(test, HWLINE_CPU_FREE, HWLINE_UNKNOWN);
    hwturn_test_value(test, HWLINE_MEM_FREE, 40000000);
    hwturn_test_next(test, 1000);
    hwturn_test_value(test, HWLINE_CPU_SIZE, 8000);
    test_line.span_ms = 0;
    CHECK(test, !hwturn_fill(&test_before, &test_after, &test_line));
    hwturn_test_value(test, HWLINE_CPU_SIZE, HWLINE_UNKNOWN);
}

CTEST_SUITE(
    "hwturn",
    {"container", hwturn_test_container},
    {"host", hwturn_test_host},
    {"shared_parent", hwturn_test_shared_parent},
    {"group_deleted", hwturn_test_group_deleted},
    {"group_made_again", hwturn_test_group_made_again},
    {"child_held", hwturn_test_child_held},
    {"two_groups", hwturn_test_two_groups},
    {"threads_changed", hwturn_test_threads_changed})
