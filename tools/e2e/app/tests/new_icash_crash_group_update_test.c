#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashsweep.h"

static const icashsweep_row group_update = {{ICASHFAKE_GROUP_UPDATE, ICASHFAKE_ANSWERED, NULL, 0, false, false}, 1, 2, ICASHSWEEP_FAR};
static const icashsweep_row group_update_lost = {{ICASHFAKE_GROUP_UPDATE, ICASHFAKE_LOST_UNANSWERED, NULL, 0, false, false}, 2, 3, ICASHSWEEP_FAR};

static void icashsweep_group_update_1(ctest_t *test) { icashsweep_run(test, &group_update, 0); }
static void icashsweep_group_update_2(ctest_t *test) { icashsweep_run(test, &group_update, 1); }
static void icashsweep_group_update_3(ctest_t *test) { icashsweep_run(test, &group_update, 2); }
static void icashsweep_group_update_4(ctest_t *test) { icashsweep_run(test, &group_update, 3); }
static void icashsweep_group_update_5(ctest_t *test) { icashsweep_run(test, &group_update, 4); }
static void icashsweep_group_update_6(ctest_t *test) { icashsweep_run(test, &group_update, 5); }
static void icashsweep_group_update_7(ctest_t *test) { icashsweep_run(test, &group_update, 6); }
static void icashsweep_group_update_8(ctest_t *test) { icashsweep_run(test, &group_update, 7); }
static void icashsweep_group_update_9(ctest_t *test) { icashsweep_run(test, &group_update, 8); }
static void icashsweep_group_update_10(ctest_t *test) { icashsweep_run(test, &group_update, 9); }
static void icashsweep_group_update_11(ctest_t *test) { icashsweep_run(test, &group_update, 10); }
static void icashsweep_group_update_12(ctest_t *test) { icashsweep_run(test, &group_update, 11); }
static void icashsweep_group_update_13(ctest_t *test) { icashsweep_run(test, &group_update, 12); }
static void icashsweep_group_update_14(ctest_t *test) { icashsweep_run(test, &group_update, 13); }
static void icashsweep_group_update_lost_1(ctest_t *test) { icashsweep_run(test, &group_update_lost, 0); }
static void icashsweep_group_update_lost_2(ctest_t *test) { icashsweep_run(test, &group_update_lost, 1); }
static void icashsweep_group_update_lost_3(ctest_t *test) { icashsweep_run(test, &group_update_lost, 2); }
static void icashsweep_group_update_lost_4(ctest_t *test) { icashsweep_run(test, &group_update_lost, 3); }
static void icashsweep_group_update_lost_5(ctest_t *test) { icashsweep_run(test, &group_update_lost, 4); }
static void icashsweep_group_update_lost_6(ctest_t *test) { icashsweep_run(test, &group_update_lost, 5); }
static void icashsweep_group_update_lost_7(ctest_t *test) { icashsweep_run(test, &group_update_lost, 6); }
static void icashsweep_group_update_lost_8(ctest_t *test) { icashsweep_run(test, &group_update_lost, 7); }
static void icashsweep_group_update_lost_9(ctest_t *test) { icashsweep_run(test, &group_update_lost, 8); }
static void icashsweep_group_update_lost_10(ctest_t *test) { icashsweep_run(test, &group_update_lost, 9); }
static void icashsweep_group_update_lost_11(ctest_t *test) { icashsweep_run(test, &group_update_lost, 10); }
static void icashsweep_group_update_lost_12(ctest_t *test) { icashsweep_run(test, &group_update_lost, 11); }
static void icashsweep_group_update_lost_13(ctest_t *test) { icashsweep_run(test, &group_update_lost, 12); }
static void icashsweep_group_update_lost_14(ctest_t *test) { icashsweep_run(test, &group_update_lost, 13); }

CTEST_SUITE("new_icash_crash_group_update",
            {"group_update_1_of_14", icashsweep_group_update_1}, {"group_update_2_of_14", icashsweep_group_update_2},
            {"group_update_3_of_14", icashsweep_group_update_3}, {"group_update_4_of_14", icashsweep_group_update_4},
            {"group_update_5_of_14", icashsweep_group_update_5}, {"group_update_6_of_14", icashsweep_group_update_6},
            {"group_update_7_of_14", icashsweep_group_update_7}, {"group_update_8_of_14", icashsweep_group_update_8},
            {"group_update_9_of_14", icashsweep_group_update_9}, {"group_update_10_of_14", icashsweep_group_update_10},
            {"group_update_11_of_14", icashsweep_group_update_11}, {"group_update_12_of_14", icashsweep_group_update_12},
            {"group_update_13_of_14", icashsweep_group_update_13}, {"group_update_14_of_14", icashsweep_group_update_14},
            {"group_update_lost_1_of_14", icashsweep_group_update_lost_1}, {"group_update_lost_2_of_14", icashsweep_group_update_lost_2},
            {"group_update_lost_3_of_14", icashsweep_group_update_lost_3}, {"group_update_lost_4_of_14", icashsweep_group_update_lost_4},
            {"group_update_lost_5_of_14", icashsweep_group_update_lost_5}, {"group_update_lost_6_of_14", icashsweep_group_update_lost_6},
            {"group_update_lost_7_of_14", icashsweep_group_update_lost_7}, {"group_update_lost_8_of_14", icashsweep_group_update_lost_8},
            {"group_update_lost_9_of_14", icashsweep_group_update_lost_9}, {"group_update_lost_10_of_14", icashsweep_group_update_lost_10},
            {"group_update_lost_11_of_14", icashsweep_group_update_lost_11}, {"group_update_lost_12_of_14", icashsweep_group_update_lost_12},
            {"group_update_lost_13_of_14", icashsweep_group_update_lost_13}, {"group_update_lost_14_of_14", icashsweep_group_update_lost_14})
