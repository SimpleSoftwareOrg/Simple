#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashsweep.h"

static const icashsweep_row item_add_landed = {{ICASHFAKE_ITEM_ADD, ICASHFAKE_LANDED_UNANSWERED, NULL, 0, false, false}, 1, 1, ICASHSWEEP_FAR};

static void icashsweep_item_add_landed_1(ctest_t *test) { icashsweep_run(test, &item_add_landed, 0); }
static void icashsweep_item_add_landed_2(ctest_t *test) { icashsweep_run(test, &item_add_landed, 1); }
static void icashsweep_item_add_landed_3(ctest_t *test) { icashsweep_run(test, &item_add_landed, 2); }
static void icashsweep_item_add_landed_4(ctest_t *test) { icashsweep_run(test, &item_add_landed, 3); }
static void icashsweep_item_add_landed_5(ctest_t *test) { icashsweep_run(test, &item_add_landed, 4); }
static void icashsweep_item_add_landed_6(ctest_t *test) { icashsweep_run(test, &item_add_landed, 5); }
static void icashsweep_item_add_landed_7(ctest_t *test) { icashsweep_run(test, &item_add_landed, 6); }
static void icashsweep_item_add_landed_8(ctest_t *test) { icashsweep_run(test, &item_add_landed, 7); }
static void icashsweep_item_add_landed_9(ctest_t *test) { icashsweep_run(test, &item_add_landed, 8); }
static void icashsweep_item_add_landed_10(ctest_t *test) { icashsweep_run(test, &item_add_landed, 9); }
static void icashsweep_item_add_landed_11(ctest_t *test) { icashsweep_run(test, &item_add_landed, 10); }
static void icashsweep_item_add_landed_12(ctest_t *test) { icashsweep_run(test, &item_add_landed, 11); }
static void icashsweep_item_add_landed_13(ctest_t *test) { icashsweep_run(test, &item_add_landed, 12); }
static void icashsweep_item_add_landed_14(ctest_t *test) { icashsweep_run(test, &item_add_landed, 13); }

CTEST_SUITE("new_icash_crash_item_add_landed",
            {"item_add_landed_1_of_14", icashsweep_item_add_landed_1}, {"item_add_landed_2_of_14", icashsweep_item_add_landed_2},
            {"item_add_landed_3_of_14", icashsweep_item_add_landed_3}, {"item_add_landed_4_of_14", icashsweep_item_add_landed_4},
            {"item_add_landed_5_of_14", icashsweep_item_add_landed_5}, {"item_add_landed_6_of_14", icashsweep_item_add_landed_6},
            {"item_add_landed_7_of_14", icashsweep_item_add_landed_7}, {"item_add_landed_8_of_14", icashsweep_item_add_landed_8},
            {"item_add_landed_9_of_14", icashsweep_item_add_landed_9}, {"item_add_landed_10_of_14", icashsweep_item_add_landed_10},
            {"item_add_landed_11_of_14", icashsweep_item_add_landed_11}, {"item_add_landed_12_of_14", icashsweep_item_add_landed_12},
            {"item_add_landed_13_of_14", icashsweep_item_add_landed_13}, {"item_add_landed_14_of_14", icashsweep_item_add_landed_14})
