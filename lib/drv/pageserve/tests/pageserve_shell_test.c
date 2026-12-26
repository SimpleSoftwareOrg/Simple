#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { SHELL_ROOM = 4096, SHELL_LONGEST = 128 };

static const char *const SHELL_PAGES[] = {
    "/", "/night/2026-12-26", "/pick/person", "/nights?open=1", "/no-such-page", "/a_b.c-d/9", "/look/more", "/pictures", "/text-list"};
static const char *const SHELL_NEVER_PAGES[] = {
    "/ui/1/jui.js", "/cdn-cgi/trace", "/app/", "/app/club.js", "/pic/1", "/press", "/text", "/receipt", "/pic-ok", "/pic-ok?number=1"};
static const char *const SHELL_WRONG_PAGES[] = {"/../a", "/a..b", "/Night", "/a%20b", "/a+b", "/a//..", "//other.example.org/a",
                                                "/a//b", "/a/..//", "//", "*", "/a~b", "/a:b"};

static void pageserve_every_address_gives_the_same_shell(ctest_t *test) {
    static char first[SHELL_ROOM];
    size_t len = 0;
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof SHELL_PAGES / sizeof SHELL_PAGES[0]; index++) {
        pageserve_kit_ask ask = pageserve_kit_get(SHELL_PAGES[index]);
        pageserve_kit_client *client = pageserve_kit_send(&ask);
        pageserve_kit_turns(2);
        CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
        CHECK(test, client->closed && client->out_len < sizeof first);
        if (index == 0) {
            len = client->out_len;
            memcpy(first, client->output, len);
        }
        CHECK_EQ_MEM(test, client->output, client->out_len, first, len);
    }
}

static void pageserve_reserved_addresses_are_never_pages(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof SHELL_NEVER_PAGES / sizeof SHELL_NEVER_PAGES[0]; index++) {
        CHECK_EQ_U64(test, pageserve_kit_told_target(SHELL_NEVER_PAGES[index]), 404);
    }
}

static void pageserve_other_signs_are_no_page(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof SHELL_WRONG_PAGES / sizeof SHELL_WRONG_PAGES[0]; index++) {
        CHECK_EQ_U64(test, pageserve_kit_told_target(SHELL_WRONG_PAGES[index]), 400);
    }
}

static void pageserve_a_page_address_has_at_most_128_bytes(ctest_t *test) {
    char target[SHELL_LONGEST + 2];
    CHECK(test, pageserve_kit_start());
    memset(target, 'a', sizeof target);
    target[0] = '/';
    target[SHELL_LONGEST] = 0;
    CHECK_EQ_U64(test, strlen(target), 128);
    CHECK_EQ_U64(test, pageserve_kit_told_target(target), 200);
    target[SHELL_LONGEST] = 'a';
    target[SHELL_LONGEST + 1] = 0;
    CHECK_EQ_U64(test, pageserve_kit_told_target(target), 400);
}

static void pageserve_the_shell_names_the_present_mark(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    client = pageserve_kit_send(&ask);
    pageserve_kit_turns(2);
    CHECK(test, !pageserve_kit_says(client, "000000000000"));
    CHECK(test, pageserve_kit_says(client, "/app/bfd2632829b8/club.css"));
    CHECK(test, pageserve_kit_says(client, "/app/bfd2632829b8/club.js"));
}

static void pageserve_signed_in_has_its_own_small_page(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/app/in");
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    ask.fetch_site = "none";
    client = pageserve_kit_send(&ask);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_says(client, "You are signed in. Go back to the other page."));
}

CTEST_SUITE("pageserve_shell", {"every_address_gives_the_same_shell", pageserve_every_address_gives_the_same_shell},
            {"reserved_addresses_are_never_pages", pageserve_reserved_addresses_are_never_pages},
            {"other_signs_are_no_page", pageserve_other_signs_are_no_page},
            {"a_page_address_has_at_most_128_bytes", pageserve_a_page_address_has_at_most_128_bytes},
            {"the_shell_names_the_present_mark", pageserve_the_shell_names_the_present_mark},
            {"signed_in_has_its_own_small_page", pageserve_signed_in_has_its_own_small_page})
