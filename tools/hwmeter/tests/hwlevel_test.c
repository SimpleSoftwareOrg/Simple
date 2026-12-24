#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwlevel.h"
#include "tools/hwmeter/tests/hwtree.h"

static hwlevel_set test_set;
static hwread test_reader;
static hwshot test_shot;
static char test_long[HWLEVEL_PATH_MAX + 2];

static hwlevel_rc hwlevel_test_find(const char *own, const char *given) {
    return hwlevel_find(core_str_from_cstr(own), core_str_from_cstr(given), &test_set);
}

static void hwlevel_test_group(ctest_t *test, uint32_t index, const char *path) {
    CHECK(test, index < test_set.groups);
    CHECK(test, core_str_eq(test_set.group[index], core_str_from_cstr(path)));
}

static void hwlevel_test_down_to_the_common_one(ctest_t *test) {
    CHECK_EQ_I64(test, hwlevel_test_find("/work/probe/a", "/work/box,/work/other"), HWLEVEL_OK);
    CHECK_EQ_U64(test, test_set.givens, 2);
    CHECK_EQ_U64(test, test_set.groups, 2);
    hwlevel_test_group(test, 0, "/");
    hwlevel_test_group(test, 1, "/work");
    CHECK_EQ_I64(test, hwlevel_test_find("/work/a/b", "/work/a"), HWLEVEL_OK);
    CHECK_EQ_U64(test, test_set.groups, 3);
    hwlevel_test_group(test, 2, "/work/a");
    CHECK_EQ_I64(test, hwlevel_test_find("/work/box", "/work/boxes"), HWLEVEL_OK);
    CHECK_EQ_U64(test, test_set.groups, 2);
    CHECK_EQ_I64(test, hwlevel_test_find("/work/a", "/work/a/b,/else"), HWLEVEL_OK);
    CHECK_EQ_U64(test, test_set.groups, 1);
    CHECK_EQ_I64(test, hwlevel_test_find("/", "/"), HWLEVEL_OK);
    CHECK_EQ_U64(test, test_set.groups, 1);
    hwlevel_test_group(test, 0, "/");
}

static void hwlevel_test_private_group(ctest_t *test) {
    hwtree_host();
    test_reader.ops = &hwtree_ops;
    CHECK_EQ_I64(test, hwread_levels(&test_reader, core_str_from_cstr("/work/box"), &test_set), HWLEVEL_OK);
    CHECK_EQ_U64(test, test_set.groups, 2);
    hwread_shot(&test_reader, &test_set, &test_shot);
    CHECK_EQ_I64(test, test_shot.level[0].value[HWREAD_MEM_LIMIT], 67108864);
    for (uint32_t index = 1; index < test_shot.levels; index++) {
        CHECK_EQ_I64(test, test_shot.level[index].value[HWREAD_MEM_LIMIT], INT64_MAX);
        CHECK_EQ_I64(test, test_shot.level[index].value[HWREAD_CPU_LIMIT], INT64_MAX);
        CHECK_EQ_I64(test, test_shot.level[index].value[HWREAD_SWAP_LIMIT], INT64_MAX);
    }
    CHECK_EQ_I64(test, test_shot.given[0].value[HWREAD_MEM_USE], 16 * 1024 * 1024);
}

static void hwlevel_test_inside(ctest_t *test) {
    CHECK_EQ_I64(test, hwlevel_test_find("/a", "/work,/work/box"), HWLEVEL_INSIDE);
    CHECK_EQ_I64(test, hwlevel_test_find("/a", "/work/box,/work"), HWLEVEL_INSIDE);
    CHECK_EQ_I64(test, hwlevel_test_find("/a", "/work,/else,/work"), HWLEVEL_INSIDE);
    CHECK_EQ_I64(test, hwlevel_test_find("/a", "/,/work"), HWLEVEL_INSIDE);
    CHECK_EQ_I64(test, hwlevel_test_find("/a", "/work,/works"), HWLEVEL_OK);
}

static void hwlevel_test_bad_paths(ctest_t *test) {
    static const char *const refused[] = {"/work,", ",/work", "", "work", "//", "/work/", "/work//box", "/work/../box", "/./box", "/a\nb"};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_I64(test, hwlevel_test_find("/a", refused[index]), HWLEVEL_BAD_PATH);
    }
    for (size_t index = 2; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_I64(test, hwlevel_test_find(refused[index], "/a"), HWLEVEL_NO_OWN);
    }
}

static void hwlevel_test_too_many(ctest_t *test) {
    CHECK_EQ_I64(test, hwlevel_test_find("/a", "/b,/c,/d,/e"), HWLEVEL_OK);
    CHECK_EQ_I64(test, hwlevel_test_find("/a", "/b,/c,/d,/e,/f"), HWLEVEL_TOO_MANY);
    CHECK_EQ_I64(test, hwlevel_test_find("/1/2/3/4/5/6/7/8/9/10/11/12/13/14", "/1/2/3/4/5/6/7/8/9/10/11/12/13/14"), HWLEVEL_OK);
    CHECK_EQ_U64(test, test_set.groups, HWLEVEL_GROUPS_MAX);
    CHECK_EQ_I64(test, hwlevel_test_find("/1/2/3/4/5/6/7/8/9/10/11/12/13/14/15", "/1/2/3/4/5/6/7/8/9/10/11/12/13/14/15"),
                 HWLEVEL_TOO_DEEP);
    memset(test_long, 'a', HWLEVEL_PATH_MAX);
    test_long[0] = '/';
    CHECK_EQ_I64(test, hwlevel_test_find("/a", test_long), HWLEVEL_BAD_PATH);
    CHECK_EQ_I64(test, hwlevel_test_find(test_long, "/a"), HWLEVEL_NO_OWN);
    test_long[HWLEVEL_PATH_MAX - 1] = '\0';
    CHECK_EQ_I64(test, hwlevel_test_find(test_long, test_long), HWLEVEL_OK);
}

CTEST_SUITE(
    "hwlevel",
    {"down_to_the_common_one", hwlevel_test_down_to_the_common_one},
    {"private_group", hwlevel_test_private_group},
    {"inside", hwlevel_test_inside},
    {"bad_paths", hwlevel_test_bad_paths},
    {"too_many", hwlevel_test_too_many})
