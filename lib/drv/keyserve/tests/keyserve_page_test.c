#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const keyserve_kit_client *keyserve_fetch(ctest_t *test, const char *target) {
    keyserve_kit_ask ask = keyserve_kit_get(target);
    const keyserve_kit_client *client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(2));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 200);
    CHECK(test, client->closed);
    return client;
}

static void keyserve_check_shield(ctest_t *test, const keyserve_kit_client *client) {
    CHECK(test, keyserve_kit_says(client, "\r\nContent-Security-Policy: default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; "
                                          "worker-src 'self'; connect-src 'self' blob:; "
                                          "style-src 'self' 'sha256-wWTPfh8lqGPmQYpjl/NBs/vuOlWkMcWNUo/aownqFNQ='; form-action 'none'; "
                                          "frame-ancestors 'none'; base-uri 'none'\r\n"));
    CHECK(test, keyserve_kit_says(client, "Cache-Control: no-store\r\n"));
    CHECK(test, keyserve_kit_says(client, "Referrer-Policy: no-referrer\r\n"));
    CHECK(test, keyserve_kit_says(client, "X-Content-Type-Options: nosniff\r\n"));
    CHECK(test, keyserve_kit_says(client, "Cross-Origin-Resource-Policy: same-origin\r\n"));
    CHECK(test, keyserve_kit_says(client, "Connection: close\r\n"));
}

static void keyserve_an_owner_gets_the_three_files(ctest_t *test) {
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_fetch(test, "/keys");
    CHECK(test, keyserve_kit_says(client, "Content-Type: text/html; charset=utf-8\r\nContent-Length: 34\r\n"));
    CHECK(test, core_str_eq(keyserve_kit_body(client), core_str_from_cstr("<!doctype html><title>Keys</title>")));
    keyserve_check_shield(test, client);
    client = keyserve_fetch(test, "/keys/app.js");
    CHECK(test, keyserve_kit_says(client, "Content-Type: text/javascript; charset=utf-8\r\n"));
    CHECK(test, core_str_eq(keyserve_kit_body(client), core_str_from_cstr("'use strict';")));
    keyserve_check_shield(test, client);
    client = keyserve_fetch(test, "/keys/app.css");
    CHECK(test, keyserve_kit_says(client, "Content-Type: text/css; charset=utf-8\r\n"));
    CHECK(test, core_str_eq(keyserve_kit_body(client), core_str_from_cstr("body{margin:0}")));
    keyserve_check_shield(test, client);
}

static void keyserve_the_page_itself_opens_from_a_link_and_its_parts_do_not(ctest_t *test) {
    keyserve_kit_ask ask;
    CHECK(test, keyserve_kit_start());
    ask = keyserve_kit_get("/keys");
    ask.fetch_site = "none";
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    ask = keyserve_kit_get("/keys/list");
    ask.fetch_site = "cross-site";
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 403);
    ask.fetch_site = NULL;
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 403);
}

static void keyserve_the_list_names_every_key_and_who_asks(ctest_t *test) {
    static const char first[] =
        "\"keys\":[{\"number\":1,\"service\":\"Alpha\",\"title\":\"Token\",\"hint\":\"From the test console\","
        "\"account\":\"test\",\"form\":\"long_key\",\"set\":false,\"removed\":false,\"you\":false,\"at\":0,\"change\":0,"
        "\"fingerprint\":\"\",\"has_previous\":false}";
    static const char last[] =
        "{\"number\":5,\"service\":\"Hooks\",\"title\":\"Secret\",\"hint\":\"Twelve signs or more\",\"account\":\"none\","
        "\"form\":\"short_secret\",\"set\":false,";
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_fetch(test, "/keys/list");
    CHECK(test, keyserve_kit_says(client, "Content-Type: application/json\r\n"));
    CHECK(test, core_str_starts_with(keyserve_kit_body(client), core_str_from_cstr("{\"email\":\"ana@example.com\",\"run\":\"")));
    CHECK(test, keyserve_kit_says(client, first) && !keyserve_kit_says(client, "logged"));
    CHECK(test, keyserve_kit_says(client, "\"account\":\"live\""));
    CHECK(test, keyserve_kit_says(client, last));
    CHECK(test, keyserve_kit_says(client, "\"has_previous\":false}]}"));
    keyserve_check_shield(test, client);
}

static void keyserve_the_list_shows_a_set_key_without_its_value_or_length(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", "alpha-first-value-0123456789");
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    client = keyserve_fetch(test, "/keys/list");
    CHECK(test, keyserve_kit_says(client, "\"set\":true,\"removed\":false,\"you\":true,\"at\":1765000200,\"change\":1,\"fingerprint\":\""));
    CHECK(test, !keyserve_kit_says(client, "alpha-first") && !keyserve_kit_says(client, "length"));
    ask = keyserve_kit_get("/keys/list");
    ask.token = keyserve_kit_second_token;
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(2));
    CHECK(test, keyserve_kit_says(client, "\"email\":\"boris@example.com\""));
    CHECK(test, keyserve_kit_says(client, "\"set\":true,\"removed\":false,\"you\":false,\"at\":1765000200,\"change\":1,"));
}

CTEST_SUITE("keyserve_page", {"an_owner_gets_the_three_files", keyserve_an_owner_gets_the_three_files},
            {"the_page_itself_opens_from_a_link_and_its_parts_do_not", keyserve_the_page_itself_opens_from_a_link_and_its_parts_do_not},
            {"the_list_names_every_key_and_who_asks", keyserve_the_list_names_every_key_and_who_asks},
            {"the_list_shows_a_set_key_without_its_value_or_length", keyserve_the_list_shows_a_set_key_without_its_value_or_length})
