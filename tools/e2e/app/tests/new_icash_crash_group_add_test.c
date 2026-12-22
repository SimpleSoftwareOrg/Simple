#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashsweep.h"

static const icashsweep_row group_add = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_ANSWERED, NULL, 0, false, false}, 1, 1, ICASHSWEEP_FAR};

static void icashsweep_group_add_1(ctest_t *test) { icashsweep_run(test, &group_add, 0); }
static void icashsweep_group_add_2(ctest_t *test) { icashsweep_run(test, &group_add, 1); }
static void icashsweep_group_add_3(ctest_t *test) { icashsweep_run(test, &group_add, 2); }
static void icashsweep_group_add_4(ctest_t *test) { icashsweep_run(test, &group_add, 3); }
static void icashsweep_group_add_5(ctest_t *test) { icashsweep_run(test, &group_add, 4); }
static void icashsweep_group_add_6(ctest_t *test) { icashsweep_run(test, &group_add, 5); }
static void icashsweep_group_add_7(ctest_t *test) { icashsweep_run(test, &group_add, 6); }
static void icashsweep_group_add_8(ctest_t *test) { icashsweep_run(test, &group_add, 7); }
static void icashsweep_group_add_9(ctest_t *test) { icashsweep_run(test, &group_add, 8); }
static void icashsweep_group_add_10(ctest_t *test) { icashsweep_run(test, &group_add, 9); }
static void icashsweep_group_add_11(ctest_t *test) { icashsweep_run(test, &group_add, 10); }
static void icashsweep_group_add_12(ctest_t *test) { icashsweep_run(test, &group_add, 11); }
static void icashsweep_group_add_13(ctest_t *test) { icashsweep_run(test, &group_add, 12); }
static void icashsweep_group_add_14(ctest_t *test) { icashsweep_run(test, &group_add, 13); }

CTEST_SUITE("new_icash_crash_group_add",
            {"group_add_1_of_14", icashsweep_group_add_1}, {"group_add_2_of_14", icashsweep_group_add_2}, {"group_add_3_of_14", icashsweep_group_add_3},
            {"group_add_4_of_14", icashsweep_group_add_4}, {"group_add_5_of_14", icashsweep_group_add_5}, {"group_add_6_of_14", icashsweep_group_add_6},
            {"group_add_7_of_14", icashsweep_group_add_7}, {"group_add_8_of_14", icashsweep_group_add_8}, {"group_add_9_of_14", icashsweep_group_add_9},
            {"group_add_10_of_14", icashsweep_group_add_10}, {"group_add_11_of_14", icashsweep_group_add_11},
            {"group_add_12_of_14", icashsweep_group_add_12}, {"group_add_13_of_14", icashsweep_group_add_13},
            {"group_add_14_of_14", icashsweep_group_add_14})
