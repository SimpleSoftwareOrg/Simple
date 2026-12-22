#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashsweep.h"

static const icashsweep_row at_login = {{ICASHFAKE_ITEM_UPDATE, ICASHFAKE_ANSWERED, "login", 0, false, false}, 1, 2, ICASHSWEEP_CLOSE};
static const icashsweep_row at_listing = {{ICASHFAKE_ITEM_UPDATE, ICASHFAKE_ANSWERED, "get-sale-items", 0, false, false}, 1, 2, ICASHSWEEP_CLOSE};

static void icashsweep_at_login_1(ctest_t *test) { icashsweep_run(test, &at_login, 0); }
static void icashsweep_at_login_2(ctest_t *test) { icashsweep_run(test, &at_login, 1); }
static void icashsweep_at_login_3(ctest_t *test) { icashsweep_run(test, &at_login, 2); }
static void icashsweep_at_login_4(ctest_t *test) { icashsweep_run(test, &at_login, 3); }
static void icashsweep_at_login_5(ctest_t *test) { icashsweep_run(test, &at_login, 4); }
static void icashsweep_at_login_6(ctest_t *test) { icashsweep_run(test, &at_login, 5); }
static void icashsweep_at_login_7(ctest_t *test) { icashsweep_run(test, &at_login, 6); }
static void icashsweep_at_login_8(ctest_t *test) { icashsweep_run(test, &at_login, 7); }
static void icashsweep_at_login_9(ctest_t *test) { icashsweep_run(test, &at_login, 8); }
static void icashsweep_at_login_10(ctest_t *test) { icashsweep_run(test, &at_login, 9); }
static void icashsweep_at_login_11(ctest_t *test) { icashsweep_run(test, &at_login, 10); }
static void icashsweep_at_login_12(ctest_t *test) { icashsweep_run(test, &at_login, 11); }
static void icashsweep_at_login_13(ctest_t *test) { icashsweep_run(test, &at_login, 12); }
static void icashsweep_at_login_14(ctest_t *test) { icashsweep_run(test, &at_login, 13); }
static void icashsweep_at_listing_1(ctest_t *test) { icashsweep_run(test, &at_listing, 0); }
static void icashsweep_at_listing_2(ctest_t *test) { icashsweep_run(test, &at_listing, 1); }
static void icashsweep_at_listing_3(ctest_t *test) { icashsweep_run(test, &at_listing, 2); }
static void icashsweep_at_listing_4(ctest_t *test) { icashsweep_run(test, &at_listing, 3); }
static void icashsweep_at_listing_5(ctest_t *test) { icashsweep_run(test, &at_listing, 4); }
static void icashsweep_at_listing_6(ctest_t *test) { icashsweep_run(test, &at_listing, 5); }
static void icashsweep_at_listing_7(ctest_t *test) { icashsweep_run(test, &at_listing, 6); }
static void icashsweep_at_listing_8(ctest_t *test) { icashsweep_run(test, &at_listing, 7); }
static void icashsweep_at_listing_9(ctest_t *test) { icashsweep_run(test, &at_listing, 8); }
static void icashsweep_at_listing_10(ctest_t *test) { icashsweep_run(test, &at_listing, 9); }
static void icashsweep_at_listing_11(ctest_t *test) { icashsweep_run(test, &at_listing, 10); }
static void icashsweep_at_listing_12(ctest_t *test) { icashsweep_run(test, &at_listing, 11); }
static void icashsweep_at_listing_13(ctest_t *test) { icashsweep_run(test, &at_listing, 12); }
static void icashsweep_at_listing_14(ctest_t *test) { icashsweep_run(test, &at_listing, 13); }

CTEST_SUITE("new_icash_crash_remote",
            {"at_login_1_of_14", icashsweep_at_login_1}, {"at_login_2_of_14", icashsweep_at_login_2}, {"at_login_3_of_14", icashsweep_at_login_3},
            {"at_login_4_of_14", icashsweep_at_login_4}, {"at_login_5_of_14", icashsweep_at_login_5}, {"at_login_6_of_14", icashsweep_at_login_6},
            {"at_login_7_of_14", icashsweep_at_login_7}, {"at_login_8_of_14", icashsweep_at_login_8}, {"at_login_9_of_14", icashsweep_at_login_9},
            {"at_login_10_of_14", icashsweep_at_login_10}, {"at_login_11_of_14", icashsweep_at_login_11}, {"at_login_12_of_14", icashsweep_at_login_12},
            {"at_login_13_of_14", icashsweep_at_login_13}, {"at_login_14_of_14", icashsweep_at_login_14},
            {"at_listing_1_of_14", icashsweep_at_listing_1}, {"at_listing_2_of_14", icashsweep_at_listing_2},
            {"at_listing_3_of_14", icashsweep_at_listing_3}, {"at_listing_4_of_14", icashsweep_at_listing_4},
            {"at_listing_5_of_14", icashsweep_at_listing_5}, {"at_listing_6_of_14", icashsweep_at_listing_6},
            {"at_listing_7_of_14", icashsweep_at_listing_7}, {"at_listing_8_of_14", icashsweep_at_listing_8},
            {"at_listing_9_of_14", icashsweep_at_listing_9}, {"at_listing_10_of_14", icashsweep_at_listing_10},
            {"at_listing_11_of_14", icashsweep_at_listing_11}, {"at_listing_12_of_14", icashsweep_at_listing_12},
            {"at_listing_13_of_14", icashsweep_at_listing_13}, {"at_listing_14_of_14", icashsweep_at_listing_14})
