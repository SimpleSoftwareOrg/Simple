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

static bool pageserve_token_wiped(void) {
    static const pageserve_work nothing;
    static const unsigned char no_head[WEBHEAD_BYTES_MAX];
    if (memcmp(pageserve_kit_driver.work.scratch, nothing.scratch, sizeof nothing.scratch) != 0) return false;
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

CTEST_SUITE("pageserve_token", {"the_page_token_opens", pageserve_the_page_token_opens},
            {"tokens_of_other_doors_are_refused", pageserve_tokens_of_other_doors_are_refused},
            {"the_page_token_is_refused_by_another_audience", pageserve_the_page_token_is_refused_by_another_audience},
            {"no_token_or_two_open_nothing", pageserve_no_token_or_two_open_nothing},
            {"every_address_asks_for_the_token", pageserve_every_address_asks_for_the_token},
            {"the_token_is_wiped_before_the_answer_is_sent", pageserve_the_token_is_wiped_before_the_answer_is_sent})
