#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/websweep.h"

static const sitefake_story update = {SITEFAKE_UPDATE, SITEFAKE_ANSWERED, NULL};
static const sitefake_story cancel = {SITEFAKE_CANCEL, SITEFAKE_ANSWERED, NULL};

static void websweep_update_1(ctest_t *test) { websweep_run(test, &update, 0); }
static void websweep_update_2(ctest_t *test) { websweep_run(test, &update, 1); }
static void websweep_update_3(ctest_t *test) { websweep_run(test, &update, 2); }
static void websweep_update_4(ctest_t *test) { websweep_run(test, &update, 3); }
static void websweep_cancel_1(ctest_t *test) { websweep_run(test, &cancel, 0); }
static void websweep_cancel_2(ctest_t *test) { websweep_run(test, &cancel, 1); }
static void websweep_cancel_3(ctest_t *test) { websweep_run(test, &cancel, 2); }
static void websweep_cancel_4(ctest_t *test) { websweep_run(test, &cancel, 3); }

CTEST_SUITE("new_website_crash_change",
            {"update_1_of_4", websweep_update_1}, {"update_2_of_4", websweep_update_2},
            {"update_3_of_4", websweep_update_3}, {"update_4_of_4", websweep_update_4},
            {"cancel_1_of_4", websweep_cancel_1}, {"cancel_2_of_4", websweep_cancel_2},
            {"cancel_3_of_4", websweep_cancel_3}, {"cancel_4_of_4", websweep_cancel_4})
