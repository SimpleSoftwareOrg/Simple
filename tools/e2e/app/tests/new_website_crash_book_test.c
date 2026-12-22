#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/websweep.h"

static const sitefake_story book = {SITEFAKE_BOOK, SITEFAKE_ANSWERED, NULL};
static const sitefake_story book_landed = {SITEFAKE_BOOK, SITEFAKE_LANDED_UNANSWERED, NULL};
static const sitefake_story book_lost = {SITEFAKE_BOOK, SITEFAKE_LOST_UNANSWERED, NULL};

static void websweep_book_1(ctest_t *test) { websweep_run(test, &book, 0); }
static void websweep_book_2(ctest_t *test) { websweep_run(test, &book, 1); }
static void websweep_book_3(ctest_t *test) { websweep_run(test, &book, 2); }
static void websweep_book_4(ctest_t *test) { websweep_run(test, &book, 3); }
static void websweep_book_landed_1(ctest_t *test) { websweep_run(test, &book_landed, 0); }
static void websweep_book_landed_2(ctest_t *test) { websweep_run(test, &book_landed, 1); }
static void websweep_book_landed_3(ctest_t *test) { websweep_run(test, &book_landed, 2); }
static void websweep_book_landed_4(ctest_t *test) { websweep_run(test, &book_landed, 3); }
static void websweep_book_lost_1(ctest_t *test) { websweep_run(test, &book_lost, 0); }
static void websweep_book_lost_2(ctest_t *test) { websweep_run(test, &book_lost, 1); }
static void websweep_book_lost_3(ctest_t *test) { websweep_run(test, &book_lost, 2); }
static void websweep_book_lost_4(ctest_t *test) { websweep_run(test, &book_lost, 3); }

CTEST_SUITE("new_website_crash_book",
            {"book_1_of_4", websweep_book_1}, {"book_2_of_4", websweep_book_2},
            {"book_3_of_4", websweep_book_3}, {"book_4_of_4", websweep_book_4},
            {"book_landed_1_of_4", websweep_book_landed_1}, {"book_landed_2_of_4", websweep_book_landed_2},
            {"book_landed_3_of_4", websweep_book_landed_3}, {"book_landed_4_of_4", websweep_book_landed_4},
            {"book_lost_1_of_4", websweep_book_lost_1}, {"book_lost_2_of_4", websweep_book_lost_2},
            {"book_lost_3_of_4", websweep_book_lost_3}, {"book_lost_4_of_4", websweep_book_lost_4})
