#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashsweep.h"

static const icashsweep_row group_add_lost = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_LOST_UNANSWERED, NULL, 0, false, false}, 2, 2, ICASHSWEEP_FAR};

static void icashsweep_group_add_lost_1(ctest_t *test) { icashsweep_run(test, &group_add_lost, 0); }
static void icashsweep_group_add_lost_2(ctest_t *test) { icashsweep_run(test, &group_add_lost, 1); }
static void icashsweep_group_add_lost_3(ctest_t *test) { icashsweep_run(test, &group_add_lost, 2); }
static void icashsweep_group_add_lost_4(ctest_t *test) { icashsweep_run(test, &group_add_lost, 3); }
static void icashsweep_group_add_lost_5(ctest_t *test) { icashsweep_run(test, &group_add_lost, 4); }
static void icashsweep_group_add_lost_6(ctest_t *test) { icashsweep_run(test, &group_add_lost, 5); }
static void icashsweep_group_add_lost_7(ctest_t *test) { icashsweep_run(test, &group_add_lost, 6); }
static void icashsweep_group_add_lost_8(ctest_t *test) { icashsweep_run(test, &group_add_lost, 7); }
static void icashsweep_group_add_lost_9(ctest_t *test) { icashsweep_run(test, &group_add_lost, 8); }
static void icashsweep_group_add_lost_10(ctest_t *test) { icashsweep_run(test, &group_add_lost, 9); }
static void icashsweep_group_add_lost_11(ctest_t *test) { icashsweep_run(test, &group_add_lost, 10); }
static void icashsweep_group_add_lost_12(ctest_t *test) { icashsweep_run(test, &group_add_lost, 11); }
static void icashsweep_group_add_lost_13(ctest_t *test) { icashsweep_run(test, &group_add_lost, 12); }
static void icashsweep_group_add_lost_14(ctest_t *test) { icashsweep_run(test, &group_add_lost, 13); }

CTEST_SUITE("new_icash_crash_group_add_lost",
            {"group_add_lost_1_of_14", icashsweep_group_add_lost_1}, {"group_add_lost_2_of_14", icashsweep_group_add_lost_2},
            {"group_add_lost_3_of_14", icashsweep_group_add_lost_3}, {"group_add_lost_4_of_14", icashsweep_group_add_lost_4},
            {"group_add_lost_5_of_14", icashsweep_group_add_lost_5}, {"group_add_lost_6_of_14", icashsweep_group_add_lost_6},
            {"group_add_lost_7_of_14", icashsweep_group_add_lost_7}, {"group_add_lost_8_of_14", icashsweep_group_add_lost_8},
            {"group_add_lost_9_of_14", icashsweep_group_add_lost_9}, {"group_add_lost_10_of_14", icashsweep_group_add_lost_10},
            {"group_add_lost_11_of_14", icashsweep_group_add_lost_11}, {"group_add_lost_12_of_14", icashsweep_group_add_lost_12},
            {"group_add_lost_13_of_14", icashsweep_group_add_lost_13}, {"group_add_lost_14_of_14", icashsweep_group_add_lost_14})
