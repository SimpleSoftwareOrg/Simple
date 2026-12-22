#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashsweep.h"

static const icashsweep_row group_add_late = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_LANDED_UNANSWERED, NULL, ICASHSWEEP_LATE_S, false, false}, 1, 1, ICASHSWEEP_FAR};

static void icashsweep_group_add_late_1(ctest_t *test) { icashsweep_run(test, &group_add_late, 0); }
static void icashsweep_group_add_late_2(ctest_t *test) { icashsweep_run(test, &group_add_late, 1); }
static void icashsweep_group_add_late_3(ctest_t *test) { icashsweep_run(test, &group_add_late, 2); }
static void icashsweep_group_add_late_4(ctest_t *test) { icashsweep_run(test, &group_add_late, 3); }
static void icashsweep_group_add_late_5(ctest_t *test) { icashsweep_run(test, &group_add_late, 4); }
static void icashsweep_group_add_late_6(ctest_t *test) { icashsweep_run(test, &group_add_late, 5); }
static void icashsweep_group_add_late_7(ctest_t *test) { icashsweep_run(test, &group_add_late, 6); }
static void icashsweep_group_add_late_8(ctest_t *test) { icashsweep_run(test, &group_add_late, 7); }
static void icashsweep_group_add_late_9(ctest_t *test) { icashsweep_run(test, &group_add_late, 8); }
static void icashsweep_group_add_late_10(ctest_t *test) { icashsweep_run(test, &group_add_late, 9); }
static void icashsweep_group_add_late_11(ctest_t *test) { icashsweep_run(test, &group_add_late, 10); }
static void icashsweep_group_add_late_12(ctest_t *test) { icashsweep_run(test, &group_add_late, 11); }
static void icashsweep_group_add_late_13(ctest_t *test) { icashsweep_run(test, &group_add_late, 12); }
static void icashsweep_group_add_late_14(ctest_t *test) { icashsweep_run(test, &group_add_late, 13); }

CTEST_SUITE("new_icash_crash_group_add_late",
            {"group_add_late_1_of_14", icashsweep_group_add_late_1}, {"group_add_late_2_of_14", icashsweep_group_add_late_2},
            {"group_add_late_3_of_14", icashsweep_group_add_late_3}, {"group_add_late_4_of_14", icashsweep_group_add_late_4},
            {"group_add_late_5_of_14", icashsweep_group_add_late_5}, {"group_add_late_6_of_14", icashsweep_group_add_late_6},
            {"group_add_late_7_of_14", icashsweep_group_add_late_7}, {"group_add_late_8_of_14", icashsweep_group_add_late_8},
            {"group_add_late_9_of_14", icashsweep_group_add_late_9}, {"group_add_late_10_of_14", icashsweep_group_add_late_10},
            {"group_add_late_11_of_14", icashsweep_group_add_late_11}, {"group_add_late_12_of_14", icashsweep_group_add_late_12},
            {"group_add_late_13_of_14", icashsweep_group_add_late_13}, {"group_add_late_14_of_14", icashsweep_group_add_late_14})
