#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { SYSTEM_PAGES = 4, SYSTEM_OFF_LINES = 5 };

static const char SYSTEM_ON[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n";
static const char SYSTEM_LOOK[] = "/look?at=/system&wide=412&line=38";
static const char *const system_titles[] = {"\"All is well\"", "\"### Requests\"", "\"### Waiting for other services\"", "\"### Room\"",
                                            "\"### Slowest today\""};
static const char *const system_others[SYSTEM_PAGES] = {"/look?at=/&wide=412&line=38", "/look?at=/menu&wide=412&line=38", "/look?at=/nights&wide=412&line=38",
                                                        "/look?at=/menu&wide=1280&line=80"};
static char system_nowhere[PAGE_KIT_REPLY_BYTES];

static bool system_start(const char *settings) {
    return page_kit_start(settings) && page_kit_club();
}

static uint32_t system_named_on(ctest_t *test, const char *token) {
    uint32_t named = 0;
    for (size_t index = 0; index < SYSTEM_PAGES; index++) {
        CHECK_EQ_I64(test, page_kit_get(system_others[index], token), 200);
        named += page_kit_says("/system");
    }
    return named;
}

static bool system_same_as_nowhere(void) {
    char *route = strstr(page_kit_reply, "\"route\":\"/system\"");
    if (route == NULL) return strcmp(page_kit_reply, system_nowhere) == 0;
    memcpy(route, "\"route\":\"/cellar\"", strlen("\"route\":\"/cellar\""));
    return strcmp(page_kit_reply, system_nowhere) == 0;
}

static void system_is_nowhere(ctest_t *test, const char *token) {
    CHECK_EQ_I64(test, page_kit_get("/look?at=/cellar&wide=412&line=38", token), 200);
    memcpy(system_nowhere, page_kit_reply, sizeof system_nowhere);
    uint32_t reads = clubd_blocks_reads();
    CHECK_EQ_I64(test, page_kit_get(SYSTEM_LOOK, token), 200);
    CHECK_EQ_U64(test, clubd_blocks_reads(), reads);
    CHECK(test, page_kit_says("There is no such page for you.") && !page_kit_says("could not"));
    CHECK(test, system_same_as_nowhere());
    CHECK_EQ_U64(test, system_named_on(test, token), 0u);
}

static void t_an_owner_sees_every_card(ctest_t *test) {
    CHECK(test, system_start(SYSTEM_ON));
    CHECK_EQ_I64(test, page_kit_get(SYSTEM_LOOK, "page01"), 200);
    for (size_t index = 0; index < sizeof system_titles / sizeof system_titles[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(system_titles[index]) ? "" : system_titles[index], "");
    }
    CHECK(test, !page_kit_says("could not be read") && !page_kit_says("could not be shown"));
    CHECK(test, system_named_on(test, "page01") >= 2u);
}

static void t_nobody_else_finds_the_page(ctest_t *test) {
    CHECK(test, system_start(SYSTEM_ON));
    system_is_nowhere(test, "page02");
}

static void t_without_its_word_it_is_nowhere_for_owners_too(ctest_t *test) {
    static const char *const lines[SYSTEM_OFF_LINES] = {"PAGE_BLOCKS=on\n", "PAGE_BLOCKS=on\nPAGE_OFF= \n", "PAGE_BLOCKS=on\nPAGE_OFF=/posts,costs\n",
                                                        "PAGE_BLOCKS=on\nPAGE_OFF=/cellar\n", "PAGE_BLOCKS=on\nPAGE_OFF=system-off,/system\n"};
    for (size_t index = 0; index < SYSTEM_OFF_LINES; index++) {
        CHECK(test, system_start(lines[index]));
        system_is_nowhere(test, "page01");
    }
}

CTEST_SUITE("page_system", {"an_owner_sees_every_card", t_an_owner_sees_every_card}, {"nobody_else_finds_the_page", t_nobody_else_finds_the_page},
            {"without_its_word_it_is_nowhere_for_owners_too", t_without_its_word_it_is_nowhere_for_owners_too})
