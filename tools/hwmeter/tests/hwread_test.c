#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/tests/hwtree.h"

static hwlevel_set test_set;
static hwread test_reader = {.ops = &hwtree_ops};
static hwshot test_shot;
static hwshot test_whole_shot;

static void hwread_test_shot(ctest_t *test, const char *given) {
    CHECK_EQ_I64(test, hwread_levels(&test_reader, core_str_from_cstr(given), &test_set), HWLEVEL_OK);
    hwread_shot(&test_reader, &test_set, &test_shot);
}

static int64_t hwread_test_given(ctest_t *test, hwread_value value) {
    hwread_test_shot(test, "/work/box");
    return test_shot.given[0].value[value];
}

static int64_t hwread_test_parent(ctest_t *test, hwread_value value) {
    hwread_test_shot(test, "/work/box");
    return test_shot.level[2].value[value];
}

static void hwread_test_hardware(ctest_t *test) {
    const int64_t *value = test_shot.level[0].value;
    hwtree_host();
    hwread_test_shot(test, "/work/box");
    CHECK_EQ_U64(test, test_shot.levels, 3);
    CHECK_EQ_U64(test, test_shot.givens, 1);
    CHECK_EQ_I64(test, value[HWREAD_CPU_LIMIT], 4000);
    CHECK_EQ_I64(test, value[HWREAD_CPU_US], 590 * 10000);
    CHECK_EQ_I64(test, value[HWREAD_MEM_LIMIT], 67108864);
    CHECK_EQ_I64(test, value[HWREAD_MEM_USE], 27108864);
    CHECK_EQ_I64(test, value[HWREAD_SWAP_LIMIT], 33554432);
    CHECK_EQ_I64(test, value[HWREAD_SWAP_USE], 554432);
    CHECK_EQ_U64(test, test_shot.whole, 0);
    CHECK_EQ_I64(test, value[HWREAD_MEM_CACHE], 7200000);
    CHECK_EQ_I64(test, value[HWREAD_MEM_TMPFS], 500000);
    CHECK_EQ_I64(test, value[HWREAD_CPU_WAIT_US], 1000);
    CHECK_EQ_I64(test, value[HWREAD_MEM_WAIT_US], 2000);
    CHECK_EQ_I64(test, value[HWREAD_IO_WAIT_US], 3000);
}

static void hwread_test_given_group(ctest_t *test) {
    hwtree_host();
    CHECK_EQ_I64(test, hwread_test_given(test, HWREAD_CPU_US), 5000000);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_CPU_LIMIT], INT64_MAX);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_CPU_PERIODS], 0);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_SWAP_USE], 1024);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_IO_WAIT_US], 300);
    hwtree_put("/sys/fs/cgroup/work/box/memory.high", "2147483648\n");
    hwtree_put("/sys/fs/cgroup/work/box/memory.max", "3221225472\n");
    CHECK_EQ_I64(test, hwread_test_given(test, HWREAD_MEM_LIMIT), 2097152);
    hwtree_drop("/sys/fs/cgroup/work/box/memory.current");
    CHECK_EQ_I64(test, hwread_test_given(test, HWREAD_MEM_USE), HWLINE_UNKNOWN);
}

static void hwread_test_container(ctest_t *test) {
    const int64_t *value = test_shot.level[1].value;
    hwtree_container();
    hwread_test_shot(test, "/");
    CHECK_EQ_U64(test, test_shot.levels, 2);
    CHECK_EQ_I64(test, value[HWREAD_CPU_LIMIT], 3000);
    CHECK_EQ_I64(test, value[HWREAD_CPU_US], 7000000);
    CHECK_EQ_I64(test, value[HWREAD_MEM_LIMIT], 3145728);
    CHECK_EQ_I64(test, value[HWREAD_MEM_USE], 843776);
}

static void hwread_test_once(ctest_t *test) {
    hwtree_container();
    hwread_test_shot(test, "/");
    CHECK_EQ_U64(test, hwtree_reads("/sys/fs/cgroup/memory.stat"), 1);
    CHECK_EQ_U64(test, hwtree_reads("/sys/fs/cgroup/cpu.max"), 1);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_CPU_US], 7000000);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_MEM_USE], 843776);
}

static void hwread_test_no_swap(ctest_t *test) {
    hwtree_container();
    hwread_test_shot(test, "/");
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_SWAP_LIMIT], 33554432);
    CHECK_EQ_I64(test, test_shot.level[1].value[HWREAD_SWAP_LIMIT], 0);
    CHECK_EQ_I64(test, test_shot.level[1].value[HWREAD_SWAP_USE], 0);
}

static void hwread_test_whole_from_highest_group(ctest_t *test) {
    hwtree_container();
    hwread_test_shot(test, "/");
    CHECK_EQ_U64(test, test_shot.whole, 1);
    CHECK_EQ_I64(test, test_shot.level[1].value[HWREAD_MEM_CACHE], 204800);
    CHECK_EQ_I64(test, test_shot.level[1].value[HWREAD_MEM_TMPFS], 102400);
    CHECK_EQ_I64(test, test_shot.level[1].value[HWREAD_CPU_WAIT_US], 11);
    CHECK_EQ_I64(test, test_shot.level[1].value[HWREAD_MEM_WAIT_US], 22);
    CHECK_EQ_I64(test, test_shot.level[1].value[HWREAD_IO_WAIT_US], 33);
}

static void hwread_test_limit_absent(ctest_t *test) {
    hwtree_host();
    CHECK_EQ_I64(test, hwread_test_parent(test, HWREAD_CPU_LIMIT), INT64_MAX);
    CHECK_EQ_I64(test, test_shot.level[2].value[HWREAD_MEM_LIMIT], INT64_MAX);
    hwtree_put("/sys/fs/cgroup/work/memory.max", "4294967296\n");
    CHECK_EQ_I64(test, hwread_test_parent(test, HWREAD_MEM_LIMIT), 4194304);
    CHECK_EQ_I64(test, test_shot.level[2].value[HWREAD_CPU_LIMIT], INT64_MAX);
}

static void hwread_test_limit_refused(ctest_t *test) {
    hwtree_host();
    hwtree_fail("/sys/fs/cgroup/work/cpu.max", EACCES);
    hwtree_fail("/sys/fs/cgroup/work/memory.high", EACCES);
    CHECK_EQ_I64(test, hwread_test_parent(test, HWREAD_CPU_LIMIT), HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_shot.level[2].value[HWREAD_MEM_LIMIT], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_shot.level[2].value[HWREAD_SWAP_LIMIT], INT64_MAX);
}

static void hwread_test_folder_gone(ctest_t *test) {
    hwtree_host();
    hwread_test_shot(test, "/work/box");
    hwtree_drop("/sys/fs/cgroup/work");
    hwread_shot(&test_reader, &test_set, &test_shot);
    for (size_t index = 0; index < HWREAD_VALUES; index++) {
        CHECK_EQ_I64(test, test_shot.level[2].value[index], HWLINE_UNKNOWN);
        CHECK_EQ_I64(test, test_shot.given[0].value[index], HWLINE_UNKNOWN);
    }
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_CPU_LIMIT], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_MEM_LIMIT], 67108864);
}

static void hwread_test_tmpfs_and_cache(ctest_t *test) {
    int64_t before;
    hwtree_host();
    before = hwread_test_given(test, HWREAD_MEM_USE);
    hwtree_put("/sys/fs/cgroup/work/box/memory.current", "19327352832\n");
    hwtree_put("/sys/fs/cgroup/work/box/memory.stat",
               "file 2147483648\nshmem 1073741824\ninactive_file 536870912\nactive_file 268435456\nslab_reclaimable 268435456\n");
    CHECK_EQ_I64(test, hwread_test_given(test, HWREAD_MEM_USE), before + 1048576);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_MEM_TMPFS], 1048576);
    hwtree_put("/sys/fs/cgroup/work/box/memory.stat",
               "file 2147483648\nshmem 0\ninactive_file 1610612736\nactive_file 268435456\nslab_reclaimable 268435456\n");
    CHECK_EQ_I64(test, hwread_test_given(test, HWREAD_MEM_USE), before);
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_MEM_CACHE], 2097152);
}

static void hwread_test_processor_set(ctest_t *test) {
    hwtree_host();
    hwtree_put("/sys/fs/cgroup/cpuset.cpus.effective", "0-3\n");
    CHECK_EQ_I64(test, (hwread_test_shot(test, "/work/box"), test_shot.level[0].value[HWREAD_CPU_LIMIT]), 4000);
    hwtree_put("/sys/fs/cgroup/work/cpuset.cpus.effective", "1,3\n");
    hwtree_put("/sys/fs/cgroup/work/probe/cpuset.cpus.effective", "0\n");
    hwread_test_shot(test, "/work/box");
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_CPU_LIMIT], 2000);
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_CPU_US], 290 * 10000);
    hwtree_put("/sys/fs/cgroup/work/cpuset.cpus.effective", "1,9\n");
    hwread_test_shot(test, "/work/box");
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_CPU_LIMIT], HWLINE_UNKNOWN);
    hwtree_fail("/sys/fs/cgroup/work/cpuset.cpus.effective", EIO);
    hwread_test_shot(test, "/work/box");
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_CPU_LIMIT], HWLINE_UNKNOWN);
}

static void hwread_test_own_group(ctest_t *test) {
    core_str_t given = core_str_from_cstr("/work/box");
    hwtree_host();
    hwtree_drop("/sys/fs/cgroup/work/probe/cgroup.controllers");
    CHECK_EQ_I64(test, hwread_levels(&test_reader, given, &test_set), HWLEVEL_NO_OWN);
    hwtree_put("/proc/self/cgroup", "0::/../../elsewhere\n");
    CHECK_EQ_I64(test, hwread_levels(&test_reader, given, &test_set), HWLEVEL_NO_OWN);
    hwtree_put("/proc/self/cgroup", "1:cpu:/old\n");
    CHECK_EQ_I64(test, hwread_levels(&test_reader, given, &test_set), HWLEVEL_NO_OWN);
    hwtree_host();
    CHECK_EQ_I64(test, hwread_levels(&test_reader, core_str_from_cstr("box"), &test_set), HWLEVEL_BAD_PATH);
}

static void hwread_test_same_or_unknown(ctest_t *test, const hwread_group *cut, const hwread_group *whole) {
    bool holds = true;
    for (size_t index = 0; index < HWREAD_VALUES; index++) {
        holds = holds && (cut->value[index] == whole->value[index] || cut->value[index] == HWLINE_UNKNOWN);
    }
    CHECK(test, holds);
}

static void hwread_test_cut_at_every_length(ctest_t *test) {
    static const char *const paths[] = {"/proc/stat", "/proc/meminfo", "/proc/pressure/io", "/sys/fs/cgroup/work/box/cpu.stat",
                                        "/sys/fs/cgroup/work/box/memory.stat", "/sys/fs/cgroup/work/box/memory.current",
                                        "/sys/fs/cgroup/work/box/cpu.max", "/sys/fs/cgroup/work/box/memory.max"};
    hwtree_host();
    hwread_test_shot(test, "/work/box");
    memcpy(&test_whole_shot, &test_shot, sizeof test_whole_shot);
    for (size_t path = 0; path < sizeof paths / sizeof paths[0]; path++) {
        for (size_t length = 0; length < 420; length++) {
            hwtree_cut(paths[path], length);
            hwread_shot(&test_reader, &test_set, &test_shot);
            hwread_test_same_or_unknown(test, &test_shot.level[0], &test_whole_shot.level[0]);
            hwread_test_same_or_unknown(test, &test_shot.given[0], &test_whole_shot.given[0]);
        }
    }
}

static void hwread_test_full_buffer(ctest_t *test) {
    static char full[HWREAD_TEXT_MAX + 1];
    hwtree_host();
    memset(full, '\n', HWREAD_TEXT_MAX);
    memcpy(full, "usage_usec 5\n", 13);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", full);
    CHECK_EQ_I64(test, hwread_test_given(test, HWREAD_CPU_US), HWLINE_UNKNOWN);
    full[HWREAD_TEXT_MAX - 1] = '\0';
    CHECK_EQ_I64(test, hwread_test_given(test, HWREAD_CPU_US), 5);
}

CTEST_SUITE(
    "hwread",
    {"hardware", hwread_test_hardware},
    {"given_group", hwread_test_given_group},
    {"container", hwread_test_container},
    {"shared_group_read_once", hwread_test_once},
    {"no_swap", hwread_test_no_swap},
    {"whole_from_highest_group", hwread_test_whole_from_highest_group},
    {"limit_absent", hwread_test_limit_absent},
    {"limit_refused", hwread_test_limit_refused},
    {"folder_gone", hwread_test_folder_gone},
    {"tmpfs_and_cache", hwread_test_tmpfs_and_cache},
    {"processor_set", hwread_test_processor_set},
    {"own_group", hwread_test_own_group},
    {"cut_at_every_length", hwread_test_cut_at_every_length},
    {"full_buffer", hwread_test_full_buffer})
