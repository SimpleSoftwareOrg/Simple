#include <stdbool.h>
#include <stddef.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

static const char SYSTEM_LOOK[] = "/look?at=/system&wide=412&line=38";
static const char SYSTEM_CLOSED[] = "There is no such page for you.";
static const char *const system_titles[] = {"\"All is well\"", "\"Requests\"", "\"Waiting for other services\"", "\"Room\"", "\"Slowest today\""};

static bool system_start(const char *settings) {
    return page_kit_start(settings) && page_kit_club();
}

static bool system_in_menu(const char *token) {
    return page_kit_get("/look?at=/menu&wide=412&line=38", token) == 200 && page_kit_says("\"to\":\"/system\"");
}

static void t_an_owner_sees_every_card(ctest_t *test) {
    CHECK(test, system_start("PAGE_BLOCKS=on\n"));
    CHECK_EQ_I64(test, page_kit_get(SYSTEM_LOOK, "page01"), 200);
    for (size_t index = 0; index < sizeof system_titles / sizeof system_titles[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(system_titles[index]) ? "" : system_titles[index], "");
    }
    CHECK(test, !page_kit_says("could not be read") && !page_kit_says("could not be shown"));
    CHECK(test, system_in_menu("page01"));
}

static void t_nobody_else_finds_the_page(ctest_t *test) {
    CHECK(test, system_start("PAGE_BLOCKS=on\n"));
    CHECK_EQ_I64(test, page_kit_get(SYSTEM_LOOK, "page02"), 200);
    CHECK(test, page_kit_says(SYSTEM_CLOSED));
    CHECK(test, !system_in_menu("page02"));
}

static void t_the_switch_closes_it_for_owners_too(ctest_t *test) {
    CHECK(test, system_start("PAGE_BLOCKS=on\nPAGE_OFF=/system\n"));
    CHECK_EQ_I64(test, page_kit_get(SYSTEM_LOOK, "page01"), 200);
    CHECK(test, page_kit_says(SYSTEM_CLOSED));
    CHECK(test, !system_in_menu("page01"));
}

CTEST_SUITE("page_system", {"an_owner_sees_every_card", t_an_owner_sees_every_card}, {"nobody_else_finds_the_page", t_nobody_else_finds_the_page},
            {"the_switch_closes_it_for_owners_too", t_the_switch_closes_it_for_owners_too})
