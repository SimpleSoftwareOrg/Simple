#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

static void t_every_block_fits_what_it_reads(ctest_t *test) {
    char problem[ROOT_PROBLEM_BYTES] = "";
    CHECK(test, clubd_root_config.check(clubd_root_config.check_context, problem, sizeof problem));
    CHECK(test, clubd_app_page.check(clubd_app_page.asks.context, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "");
}

static void t_a_block_that_does_not_fit_is_named(ctest_t *test) {
    static const char open[] = "the page's block ";
    static const char close[] = " does not fit what it reads";
    char problem[ROOT_PROBLEM_BYTES] = "";
    CHECK(test, !clubd_blocks_check(64, problem, sizeof problem));
    CHECK(test, strncmp(problem, open, strlen(open)) == 0 && strstr(problem, close) != NULL);
    CHECK(test, strstr(problem, close) > problem + strlen(open));
    CHECK(test, !clubd_blocks_check(64, problem, 0));
}

static void t_every_page_answers_an_owner(ctest_t *test) {
    static const char *const pages[] = {"/", "/nights", "/night/2027-01-16", "/shifts", "/bar", "/knowhow", "/posts", "/menu"};
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/", "page01"), 200);
    for (size_t index = 0; index < sizeof pages / sizeof pages[0]; index++) {
        char target[64];
        CHECK(test, snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", pages[index]) > 0);
        CHECK_EQ_U64(test, page_kit_get(target, "page01"), 200);
        CHECK_EQ_STR(test, page_kit_says("There is no such page for you.") ? pages[index] : "", "");
    }
}

CTEST_SUITE("clubd_page_start", {"every_block_fits_what_it_reads", t_every_block_fits_what_it_reads},
            {"a_block_that_does_not_fit_is_named", t_a_block_that_does_not_fit_is_named},
            {"every_page_answers_an_owner", t_every_page_answers_an_owner})
