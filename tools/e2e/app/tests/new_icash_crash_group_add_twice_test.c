#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashsweep.h"

static const icashsweep_row group_add_twice = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_LOST_TWICE, NULL, 0, false, false}, 1, 2, ICASHSWEEP_FAR};

static void icashsweep_group_add_twice_1(ctest_t *test) { icashsweep_run(test, &group_add_twice, 0); }
static void icashsweep_group_add_twice_2(ctest_t *test) { icashsweep_run(test, &group_add_twice, 1); }
static void icashsweep_group_add_twice_3(ctest_t *test) { icashsweep_run(test, &group_add_twice, 2); }
static void icashsweep_group_add_twice_4(ctest_t *test) { icashsweep_run(test, &group_add_twice, 3); }
static void icashsweep_group_add_twice_5(ctest_t *test) { icashsweep_run(test, &group_add_twice, 4); }
static void icashsweep_group_add_twice_6(ctest_t *test) { icashsweep_run(test, &group_add_twice, 5); }
static void icashsweep_group_add_twice_7(ctest_t *test) { icashsweep_run(test, &group_add_twice, 6); }
static void icashsweep_group_add_twice_8(ctest_t *test) { icashsweep_run(test, &group_add_twice, 7); }
static void icashsweep_group_add_twice_9(ctest_t *test) { icashsweep_run(test, &group_add_twice, 8); }
static void icashsweep_group_add_twice_10(ctest_t *test) { icashsweep_run(test, &group_add_twice, 9); }
static void icashsweep_group_add_twice_11(ctest_t *test) { icashsweep_run(test, &group_add_twice, 10); }
static void icashsweep_group_add_twice_12(ctest_t *test) { icashsweep_run(test, &group_add_twice, 11); }
static void icashsweep_group_add_twice_13(ctest_t *test) { icashsweep_run(test, &group_add_twice, 12); }
static void icashsweep_group_add_twice_14(ctest_t *test) { icashsweep_run(test, &group_add_twice, 13); }

CTEST_SUITE("new_icash_crash_group_add_twice",
            {"group_add_twice_1_of_14", icashsweep_group_add_twice_1}, {"group_add_twice_2_of_14", icashsweep_group_add_twice_2},
            {"group_add_twice_3_of_14", icashsweep_group_add_twice_3}, {"group_add_twice_4_of_14", icashsweep_group_add_twice_4},
            {"group_add_twice_5_of_14", icashsweep_group_add_twice_5}, {"group_add_twice_6_of_14", icashsweep_group_add_twice_6},
            {"group_add_twice_7_of_14", icashsweep_group_add_twice_7}, {"group_add_twice_8_of_14", icashsweep_group_add_twice_8},
            {"group_add_twice_9_of_14", icashsweep_group_add_twice_9}, {"group_add_twice_10_of_14", icashsweep_group_add_twice_10},
            {"group_add_twice_11_of_14", icashsweep_group_add_twice_11}, {"group_add_twice_12_of_14", icashsweep_group_add_twice_12},
            {"group_add_twice_13_of_14", icashsweep_group_add_twice_13}, {"group_add_twice_14_of_14", icashsweep_group_add_twice_14})
