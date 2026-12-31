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

static uint32_t token_press_begins;
static uint64_t token_starts;
static char token_raw[PAGESERVE_KIT_GIVEN];
static const char TOKEN_PRESS_BODY[] = "{\"yes\":\"00112233445566778899aabbccddeeff\"}";
static const char TOKEN_PRESS_ANSWER[] = "{\"outcome\":\"done\"}";

static void token_turns(uint32_t rounds) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    drv_turn turn = {.starts = token_starts};
    if (token_starts == 0) {
        pageserve_kit_turns(rounds);
        return;
    }
    for (uint32_t round = 0; round < rounds; round++) port.ops->turn(port.self, &turn);
}

static bool token_press_begin(void *context, const pageserve_press *press) {
    (void)context;
    (void)press;
    token_press_begins++;
    return true;
}

static pageserve_step token_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    (void)context;
    answer->handle = *handle;
    core_buf_put_str(answer->text, core_str_from_cstr(TOKEN_PRESS_ANSWER));
    return PAGESERVE_DONE;
}

static void token_press_drop(void *context, const pageserve_press_handle *handle) {
    (void)context;
    (void)handle;
}

static const pageserve_presses_ops token_press_ops = {
    .begin = token_press_begin, .step = token_press_step, .drop = token_press_drop};

static void token_press_enable(void) {
    token_press_begins = 0;
    pageserve_kit_driver.config.presses = (pageserve_presses){.context = &token_press_begins, .ops = &token_press_ops};
}

static const signin_store *token_no_keys(void *context) {
    (void)context;
    return NULL;
}

static bool token_raw_status_is(const char *raw, size_t len, uint32_t expected, bool empty) {
    pageserve_kit_client *client = pageserve_kit_connect(raw, len);
    bool good;
    if (client == NULL) return false;
    token_turns(3);
    good = pageserve_kit_status(client) == expected && (!empty || pageserve_kit_body_is(client, "{}"));
    client->gone = true;
    token_turns(1);
    good = good && client->closed;
    pageserve_kit_net_forget();
    return good;
}

static bool token_ask_503_empty(const pageserve_kit_ask *ask) {
    size_t len = pageserve_kit_write_ask(ask, token_raw, sizeof token_raw);
    return len > 0 && token_raw_status_is(token_raw, len, 503, true);
}

static size_t token_build_press(const char *name) {
    core_buf_t text;
    if (!core_buf_init(&text, token_raw, sizeof token_raw)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nHost: pages.example.org\r\n"
                                              "Origin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"));
    if (name != NULL) {
        core_buf_put_str(&text, core_str_from_cstr("Cf-Access-Jwt-Assertion: "));
        core_buf_put_str(&text, core_str_from_cstr(pageserve_kit_token(name)));
        core_buf_put_str(&text, core_str_from_cstr("\r\n"));
    }
    core_buf_put_str(&text, core_str_from_cstr("Content-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, sizeof TOKEN_PRESS_BODY - 1u);
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(TOKEN_PRESS_BODY));
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

static bool token_writes_503_empty(void) {
    pageserve_kit_ask receipt = pageserve_kit_get("/receipt");
    size_t len;
    receipt.method = "POST";
    receipt.origin = pageserve_kit_origin;
    if (!token_ask_503_empty(&receipt)) return false;
    receipt.token = NULL;
    if (!token_ask_503_empty(&receipt)) return false;
    len = token_build_press("page01");
    if (len == 0 || !token_raw_status_is(token_raw, len, 503, true)) return false;
    len = token_build_press(NULL);
    return len > 0 && token_raw_status_is(token_raw, len, 503, true);
}

static bool token_every_address_503_empty(void) {
    static const char *const targets[] = {"/", "/look?at=/&wide=412&line=38", "/app/in", "/app/bfd2632829b8/club.js",
                                          "/press", "/ui/1", "/a:b", "/missing"};
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        pageserve_kit_ask ask = pageserve_kit_get(targets[index]);
        ask.token = NULL;
        if (!token_ask_503_empty(&ask)) return false;
        ask.token = pageserve_kit_token("page01");
        if (!token_ask_503_empty(&ask)) return false;
    }
    return token_writes_503_empty() && pageserve_kit_asked.persons == 0 &&
           pageserve_kit_asked.begins == 0 && token_press_begins == 0;
}

static bool token_opens_with_keys(void) {
    size_t len = token_build_press("page01");
    if (pageserve_token_told("/", "page01") != 200 || pageserve_token_told(LOOK, "page16") != 200) return false;
    if (pageserve_token_told("/app/bfd2632829b8/club.js", "page01") != 200) return false;
    return len > 0 && token_raw_status_is(token_raw, len, 200, false) && token_press_begins == 1;
}

static bool token_take_over(void) {
    static pageserve_config config;
    config = pageserve_kit_driver.config;
    if (!pageserve_init(&pageserve_kit_driver, &config)) return false;
    pageserve_take_over(&pageserve_kit_driver, (drv_open){0});
    return true;
}

static void pageserve_bad_or_missing_keys_never_open_any_address(ctest_t *test) {
    static signin_store keys;
    const signin_store *(*saved)(void *);
    CHECK(test, pageserve_kit_start());
    token_press_enable();
    keys = pageserve_kit_keys;
    saved = pageserve_kit_driver.config.signin.keys;
    pageserve_kit_keys.store.n_keys = 0;
    CHECK(test, token_every_address_503_empty());
    pageserve_kit_keys = keys;
    pageserve_kit_keys.age_known = 0;
    CHECK(test, token_every_address_503_empty());
    pageserve_kit_keys = keys;
    pageserve_kit_keys.age_s = EDGETOKEN_KEYS_MAX_AGE_S;
    pageserve_kit_driver.config.signin.keys = token_no_keys;
    CHECK(test, token_every_address_503_empty());
    pageserve_kit_driver.config.signin.keys = saved;
    pageserve_kit_keys = keys;
    CHECK(test, token_opens_with_keys());
}

static void pageserve_stale_keys_never_open_any_address(ctest_t *test) {
    static signin_store keys;
    CHECK(test, pageserve_kit_start());
    token_press_enable();
    keys = pageserve_kit_keys;
    pageserve_kit_keys.age_s = EDGETOKEN_KEYS_MAX_AGE_S;
    CHECK(test, token_every_address_503_empty());
    pageserve_kit_keys = keys;
    CHECK(test, token_opens_with_keys());
}

static void pageserve_exchange_and_way_back_say_503_empty_without_keys(ctest_t *test) {
    static signin_store keys;
    CHECK(test, pageserve_kit_start());
    token_press_enable();
    keys = pageserve_kit_keys;
    token_starts = evhost_starts(&pageserve_kit_host);
    evhost_close(&pageserve_kit_host);
    CHECK(test, token_every_address_503_empty());
    token_starts = 0;
    pageserve_kit_keys.store.n_keys = 0;
    CHECK(test, pageserve_kit_restart() && token_take_over() && token_every_address_503_empty());
    CHECK(test, token_take_over() && token_every_address_503_empty());
    pageserve_kit_keys = keys;
    CHECK(test, token_opens_with_keys());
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
            {"without_keys_every_address_says_not_now_until_they_come", pageserve_without_keys_every_address_says_not_now_until_they_come},
            {"bad_or_missing_keys_never_open_any_address", pageserve_bad_or_missing_keys_never_open_any_address},
            {"stale_keys_never_open_any_address", pageserve_stale_keys_never_open_any_address},
            {"exchange_and_way_back_say_503_empty_without_keys", pageserve_exchange_and_way_back_say_503_empty_without_keys})
