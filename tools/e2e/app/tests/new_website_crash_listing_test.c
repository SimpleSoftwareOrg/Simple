#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/websweep.h"

static const sitefake_story check = {SITEFAKE_UPDATE, SITEFAKE_ANSWERED, "query.select.check"};
static const sitefake_story changed = {SITEFAKE_UPDATE, SITEFAKE_ANSWERED, "query.select.changed"};

static void websweep_check_1(ctest_t *test) { websweep_run(test, &check, 0); }
static void websweep_check_2(ctest_t *test) { websweep_run(test, &check, 1); }
static void websweep_check_3(ctest_t *test) { websweep_run(test, &check, 2); }
static void websweep_check_4(ctest_t *test) { websweep_run(test, &check, 3); }
static void websweep_changed_1(ctest_t *test) { websweep_run(test, &changed, 0); }
static void websweep_changed_2(ctest_t *test) { websweep_run(test, &changed, 1); }
static void websweep_changed_3(ctest_t *test) { websweep_run(test, &changed, 2); }
static void websweep_changed_4(ctest_t *test) { websweep_run(test, &changed, 3); }

CTEST_SUITE("new_website_crash_listing",
            {"check_1_of_4", websweep_check_1}, {"check_2_of_4", websweep_check_2},
            {"check_3_of_4", websweep_check_3}, {"check_4_of_4", websweep_check_4},
            {"changed_1_of_4", websweep_changed_1}, {"changed_2_of_4", websweep_changed_2},
            {"changed_3_of_4", websweep_changed_3}, {"changed_4_of_4", websweep_changed_4})
