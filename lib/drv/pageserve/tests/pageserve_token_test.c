#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static const char LOOK[] = "/look?at=/&wide=412&line=38";

static uint32_t pageserve_token_told(const char *target, const char *name) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    ask.token = name == NULL ? NULL : pageserve_kit_token(name);
    return pageserve_kit_told(&ask);
}

static void pageserve_the_page_token_opens(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_token_told("/", "page01"), 200);
    CHECK_EQ_U64(test, pageserve_token_told(LOOK, "page16"), 200);
    CHECK_EQ_STR(test, pageserve_kit_asked.email, "caller16@example.org");
}

static void pageserve_tokens_of_other_doors_are_refused(ctest_t *test) {
    static const char *const names[] = {"caller01", "page02_fresh", "page_other_key", "page_expired"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, pageserve_kit_token(names[index]) != NULL);
        CHECK_EQ_U64(test, pageserve_token_told("/", names[index]), 401);
        CHECK_EQ_U64(test, pageserve_token_told(LOOK, names[index]), 401);
    }
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void pageserve_the_page_token_is_refused_by_another_audience(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_driver.config.signin.site.token.audience = core_str_from_cstr("key-page-audience");
    CHECK_EQ_U64(test, pageserve_token_told("/", "page01"), 401);
    pageserve_kit_driver.config.signin.site.token.issuer = core_str_from_cstr("https://other.example.com");
    CHECK_EQ_U64(test, pageserve_token_told("/", "page01"), 401);
}

static void pageserve_no_token_or_two_open_nothing(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_token_told("/", NULL), 401);
    CHECK_EQ_U64(test, pageserve_token_told(LOOK, NULL), 401);
    ask.token = "aaaa.bbbb.cccc";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 401);
    ask = pageserve_kit_get("/");
    ask.extra = "Cf-Access-Jwt-Assertion: aaaa.bbbb.cccc\r\n";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 400);
}

static void pageserve_every_address_asks_for_the_token(ctest_t *test) {
    static const char *const targets[] = {"/", "/app/in", "/app/bfd2632829b8/club.js", "/press", "/ui/1", "/look", "/a:b"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        CHECK_EQ_U64(test, pageserve_token_told(targets[index], NULL), 401);
    }
}

static const char *const pageserve_doors[] = {"/", "/look?at=/&wide=412&line=38", "/app/in", "/app/bfd2632829b8/club.js", "/press"};

static void pageserve_check_nobody_asked(ctest_t *test) {
    CHECK_EQ_U64(test, pageserve_kit_asked.persons, 0);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void pageserve_another_host_is_refused_before_anybody_is_looked_up(ctest_t *test) {
    static const char *const hosts[] = {NULL, "", "other.example.org", "127.0.0.1:18101", "localhost", "pages.example.org.", "pages.example.org:443",
                                        "pages.example.or", "apages.example.org", "https://pages.example.org", "pages.example.org, other.example.org"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof hosts / sizeof hosts[0]; index++) {
        for (size_t door = 0; door < sizeof pageserve_doors / sizeof pageserve_doors[0]; door++) {
            pageserve_kit_ask ask = pageserve_kit_get(pageserve_doors[door]);
            ask.host = hosts[index];
            CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
        }
    }
    pageserve_check_nobody_asked(test);
}

static void pageserve_two_hosts_are_refused_and_capitals_are_the_same_name(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get(LOOK);
    CHECK(test, pageserve_kit_start());
    ask.extra = "Host: pages.example.org\r\n";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
    pageserve_check_nobody_asked(test);
    ask.extra = NULL;
    ask.host = "Pages.Example.ORG";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.persons, 1);
}

static void pageserve_no_token_a_forged_one_and_one_of_another_door_look_nobody_up(ctest_t *test) {
    static const char *const names[] = {NULL, "page_other_key", "caller01", "wrong_audience", "page_expired"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, names[index] == NULL || pageserve_kit_token(names[index]) != NULL);
        for (size_t door = 0; door < sizeof pageserve_doors / sizeof pageserve_doors[0]; door++) {
            CHECK_EQ_U64(test, pageserve_token_told(pageserve_doors[door], names[index]), 401);
        }
    }
    pageserve_check_nobody_asked(test);
}

static bool pageserve_token_wiped(void) {
    static const pageserve_work nothing;
    static const unsigned char no_head[WEBHEAD_BYTES_MAX];
    if (memcmp(&pageserve_kit_driver.work, &nothing, sizeof nothing) != 0) return false;
    return memcmp(pageserve_kit_driver.slots[0].head, no_head, sizeof no_head) == 0;
}

static void pageserve_the_token_is_wiped_before_the_answer_is_sent(ctest_t *test) {
    static const char *const targets[] = {"/", "/press", "/look?at=/&wide=412&line=38"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        pageserve_kit_ask ask = pageserve_kit_get(targets[index]);
        pageserve_kit_client *client = pageserve_kit_send(&ask);
        client->window = 1;
        pageserve_kit_turns(1);
        CHECK_EQ_U64(test, client->out_len, 1);
        CHECK(test, pageserve_token_wiped());
        client->gone = true;
        pageserve_kit_turns(1);
        pageserve_kit_net_forget();
    }
}

static void pageserve_without_keys_every_address_says_not_now_until_they_come(ctest_t *test) {
    static const char *const targets[] = {"/", "/look?at=/&wide=412&line=38", "/app/in", "/app/bfd2632829b8/club.js", "/press", "/ui/1", "/a:b"};
    static signin_store keys;
    CHECK(test, pageserve_kit_start());
    keys = pageserve_kit_keys;
    pageserve_kit_keys.store.n_keys = 0;
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        CHECK_EQ_U64(test, pageserve_token_told(targets[index], NULL), 503);
        CHECK_EQ_U64(test, pageserve_token_told(targets[index], "page01"), 503);
    }
    pageserve_check_nobody_asked(test);
    pageserve_kit_keys = keys;
    CHECK_EQ_U64(test, pageserve_token_told("/", "page01"), 200);
    CHECK_EQ_U64(test, pageserve_token_told(LOOK, "page16"), 200);
}

CTEST_SUITE("pageserve_token", {"the_page_token_opens", pageserve_the_page_token_opens},
            {"tokens_of_other_doors_are_refused", pageserve_tokens_of_other_doors_are_refused},
            {"the_page_token_is_refused_by_another_audience", pageserve_the_page_token_is_refused_by_another_audience},
            {"no_token_or_two_open_nothing", pageserve_no_token_or_two_open_nothing},
            {"every_address_asks_for_the_token", pageserve_every_address_asks_for_the_token},
            {"another_host_is_refused_before_anybody_is_looked_up", pageserve_another_host_is_refused_before_anybody_is_looked_up},
            {"two_hosts_are_refused_and_capitals_are_the_same_name", pageserve_two_hosts_are_refused_and_capitals_are_the_same_name},
            {"no_token_a_forged_one_and_one_of_another_door_look_nobody_up", pageserve_no_token_a_forged_one_and_one_of_another_door_look_nobody_up},
            {"the_token_is_wiped_before_the_answer_is_sent", pageserve_the_token_is_wiped_before_the_answer_is_sent},
            {"without_keys_every_address_says_not_now_until_they_come", pageserve_without_keys_every_address_says_not_now_until_they_come})
