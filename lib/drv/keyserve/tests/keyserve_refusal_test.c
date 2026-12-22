#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char VALUE[] = "alpha-first-value-0123456789";

typedef struct keyserve_told_case {
    const char *method;
    const char *target;
    uint32_t status;
} keyserve_told_case;

static void keyserve_check_unread(ctest_t *test, keyserve_kit_ask ask, uint32_t status) {
    keyserve_kit_client *client;
    ask.body = NULL;
    if (ask.length == NULL) ask.length = "28";
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), status);
    CHECK(test, core_str_eq(keyserve_kit_body(client), core_str_from_cstr("{}")));
    CHECK(test, keyserve_kit_feed(client, VALUE, sizeof VALUE - 1u) && keyserve_kit_settle(1));
    CHECK(test, keyserve_kit_slots_clean());
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 0);
    client->gone = true;
    CHECK(test, keyserve_kit_settle(1) && client->closed);
}

static void keyserve_only_an_owner_of_this_page_may_write(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", VALUE);
    CHECK(test, keyserve_kit_start());
    ask.token = NULL;
    keyserve_check_unread(test, ask, 401);
    ask.token = "not.a.token";
    keyserve_check_unread(test, ask, 401);
    ask.token = keyserve_kit_other_page_token;
    keyserve_check_unread(test, ask, 401);
    ask.token = keyserve_kit_guest_token;
    keyserve_check_unread(test, ask, 403);
    ask.token = keyserve_kit_service_token;
    keyserve_check_unread(test, ask, 403);
}

static void keyserve_only_this_pages_own_script_may_write(ctest_t *test) {
    static const char *const origins[] = {NULL, "null", "https://media.example.com", "http://keys.example.com", "https://keys.example.com/"};
    static const char *const sites[] = {NULL, "cross-site", "same-site", "none"};
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", VALUE);
    CHECK(test, keyserve_kit_start());
    for (size_t index = 0; index < sizeof origins / sizeof origins[0]; index++) {
        ask.origin = origins[index];
        keyserve_check_unread(test, ask, 403);
    }
    ask.origin = keyserve_kit_origin;
    for (size_t index = 0; index < sizeof sites / sizeof sites[0]; index++) {
        ask.fetch_site = sites[index];
        keyserve_check_unread(test, ask, 403);
    }
}

static void keyserve_nobody_but_an_owner_may_read_anything(ctest_t *test) {
    static const char *const targets[] = {"/keys", "/keys/app.js", "/keys/app.css", "/keys/list", "/keys/nothing"};
    CHECK(test, keyserve_kit_start());
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        keyserve_kit_ask ask = keyserve_kit_get(targets[index]);
        ask.token = NULL;
        CHECK_EQ_U64(test, keyserve_kit_told(&ask), 401);
        ask.token = keyserve_kit_other_page_token;
        CHECK_EQ_U64(test, keyserve_kit_told(&ask), 401);
        ask.token = keyserve_kit_guest_token;
        CHECK_EQ_U64(test, keyserve_kit_told(&ask), 403);
    }
}

static void keyserve_a_wrong_address_or_method_is_refused(ctest_t *test) {
    static const keyserve_told_case cases[] = {{"PUT", "/keys/1", 404},          {"PUT", "/keys/1/x", 404},
                                               {"PUT", "/keys/1/4294967296", 404}, {"PUT", "/keys/3/0", 404},
                                               {"PUT", "/keys/33/0", 404},       {"POST", "/keys/1/0", 405},
                                               {"PUT", "/keys/1/0/back", 405},   {"PUT", "/keys/1/0/remove", 405},
                                               {"PUT", "/keys/list", 405},       {"POST", "/keys", 405},
                                               {"DELETE", "/keys/1/0", 405}};
    CHECK(test, keyserve_kit_start());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        keyserve_kit_ask ask = keyserve_kit_put(cases[index].target, VALUE);
        ask.method = cases[index].method;
        keyserve_check_unread(test, ask, cases[index].status);
    }
}

static void keyserve_a_wrong_method_is_told_the_right_one(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/1/0");
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 405);
    CHECK(test, keyserve_kit_says(client, "Allow: PUT\r\n"));
    ask = keyserve_kit_get("/keys/1/0/back");
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK(test, keyserve_kit_says(client, "Allow: POST\r\n"));
}

static void keyserve_a_length_must_be_told_and_fit(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", VALUE);
    CHECK(test, keyserve_kit_start());
    ask.body = NULL;
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 411);
    ask.length = "0";
    keyserve_check_unread(test, ask, 400);
    ask.length = "028";
    keyserve_check_unread(test, ask, 400);
    ask.length = "1025";
    keyserve_check_unread(test, ask, 413);
    ask = keyserve_kit_post("/keys/1/0/back");
    ask.length = "1";
    keyserve_check_unread(test, ask, 413);
    ask.length = NULL;
    ask.body = NULL;
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 411);
    ask = keyserve_kit_get("/keys/list");
    ask.length = "0";
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 400);
}

static void keyserve_a_value_must_come_as_plain_text(ctest_t *test) {
    static const char *const types[] = {NULL, "text/html", "text/plain; charset=utf-8", "application/x-www-form-urlencoded", "text/plainer"};
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", VALUE);
    CHECK(test, keyserve_kit_start());
    for (size_t index = 0; index < sizeof types / sizeof types[0]; index++) {
        ask.type = types[index];
        keyserve_check_unread(test, ask, 415);
    }
    ask = keyserve_kit_post("/keys/1/0/back");
    ask.type = NULL;
    ask.length = "0";
    keyserve_check_unread(test, ask, 415);
    ask = keyserve_kit_put("/keys/1/0", VALUE);
    ask.type = "Text/Plain";
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

static void keyserve_a_doubtful_head_is_refused(ctest_t *test) {
    static const char *const extras[] = {"Transfer-Encoding: chunked\r\n", "Content-Length: 28\r\n", "Expect: 100-continue\r\n",
                                         "Origin: https://keys.example.com\r\n", "Content-Type: text/plain\r\n", " folded\r\n"};
    CHECK(test, keyserve_kit_start());
    for (size_t index = 0; index < sizeof extras / sizeof extras[0]; index++) {
        keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", VALUE);
        keyserve_kit_client *client;
        ask.extra = extras[index];
        client = keyserve_kit_send(&ask);
        CHECK(test, client != NULL && keyserve_kit_settle(2));
        CHECK(test, keyserve_kit_status(client) >= 400 && keyserve_kit_status(client) < 500);
        CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
        client->gone = true;
        CHECK(test, keyserve_kit_settle(1) && client->closed && keyserve_kit_slots_clean());
    }
}

static void keyserve_a_change_that_does_not_fit_the_book_is_refused(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_post("/keys/1/0/back");
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 409);
    ask = keyserve_kit_post("/keys/1/0/remove");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 409);
    ask = keyserve_kit_put("/keys/1/7", VALUE);
    keyserve_check_unread(test, ask, 409);
    ask = keyserve_kit_put("/keys/1/0", "short");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 422);
    ask = keyserve_kit_put("/keys/1/0", "alpha first value 0123456789");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 422);
    ask = keyserve_kit_put("/keys/1/0", VALUE);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    ask = keyserve_kit_put("/keys/1/1", VALUE);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 409);
    ask = keyserve_kit_post("/keys/1/1/back");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 409);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 1);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
}

CTEST_SUITE("keyserve_refusal", {"only_an_owner_of_this_page_may_write", keyserve_only_an_owner_of_this_page_may_write},
            {"only_this_pages_own_script_may_write", keyserve_only_this_pages_own_script_may_write},
            {"nobody_but_an_owner_may_read_anything", keyserve_nobody_but_an_owner_may_read_anything},
            {"a_wrong_address_or_method_is_refused", keyserve_a_wrong_address_or_method_is_refused},
            {"a_wrong_method_is_told_the_right_one", keyserve_a_wrong_method_is_told_the_right_one},
            {"a_length_must_be_told_and_fit", keyserve_a_length_must_be_told_and_fit},
            {"a_value_must_come_as_plain_text", keyserve_a_value_must_come_as_plain_text},
            {"a_doubtful_head_is_refused", keyserve_a_doubtful_head_is_refused},
            {"a_change_that_does_not_fit_the_book_is_refused", keyserve_a_change_that_does_not_fit_the_book_is_refused})
