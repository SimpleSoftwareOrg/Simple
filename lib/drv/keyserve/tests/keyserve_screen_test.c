#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char PREVIOUS[] = "zqxjkvwhfgmbdpyzqlxvkwjqhgfmbd";
static const char CURRENT[] = "wkvbqzjxgyfmhdpqxzvjkwbyqgmfhd";

static const char *const SCREENS[] = {"/keys/screen", "/keys/screen/again"};
static const char *const READS[] = {"/keys/list", "/keys/screen", "/keys/screen/again", "/keys/shell.js"};

static const char POLICY[] =
    "\r\nContent-Security-Policy: default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; worker-src 'self'; connect-src 'self' blob:; "
    "style-src 'self' 'sha256-wWTPfh8lqGPmQYpjl/NBs/vuOlWkMcWNUo/aownqFNQ='; form-action 'none'; frame-ancestors 'none'; "
    "base-uri 'none'\r\n";

static void keyserve_screen_leave(ctest_t *test, keyserve_kit_client *client) {
    client->gone = true;
    CHECK(test, keyserve_kit_settle(1) && client->closed);
}

static const keyserve_kit_client *keyserve_screen_asked(ctest_t *test, const keyserve_kit_ask *ask, uint32_t status) {
    keyserve_kit_client *client = keyserve_kit_send(ask);
    CHECK(test, client != NULL && keyserve_kit_settle(2));
    CHECK_EQ_U64(test, keyserve_kit_status(client), status);
    CHECK(test, keyserve_kit_says(client, POLICY));
    keyserve_screen_leave(test, client);
    return client;
}

static const keyserve_kit_client *keyserve_screen_fetch(ctest_t *test, const char *target, uint32_t status) {
    keyserve_kit_ask ask = keyserve_kit_get(target);
    return keyserve_screen_asked(test, &ask, status);
}

static void keyserve_screen_check_nothing(ctest_t *test, const keyserve_kit_client *client) {
    CHECK(test, core_str_eq(keyserve_kit_body(client), core_str_from_cstr("{}")));
    CHECK(test, keyserve_kit_says(client, "Content-Type: application/json\r\n"));
}

static void keyserve_the_screen_is_what_write_makes_of_the_view(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", CURRENT);
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_screen_fetch(test, "/keys/screen", 200);
    CHECK(test, keyserve_kit_says(client, "Content-Type: application/jsonl\r\n"));
    CHECK(test, core_str_starts_with(keyserve_kit_body(client), core_str_from_cstr("again=0 person=6 email=ana@example.com run=")));
    CHECK(test, keyserve_kit_says(client, "row=1 found=0 set=0 change=0\nrow=2 found=0 set=0 change=0\nrow=5 found=0 set=0 change=0\n"));
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    client = keyserve_screen_fetch(test, "/keys/screen/again", 200);
    CHECK(test, core_str_starts_with(keyserve_kit_body(client), core_str_from_cstr("again=1 person=6 ")));
    CHECK(test, keyserve_kit_says(client, "row=1 found=1 set=1 change=1\nrow=2 found=0 "));
    ask = keyserve_kit_post("/keys/1/1/remove");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    client = keyserve_screen_fetch(test, "/keys/screen", 200);
    CHECK(test, keyserve_kit_says(client, "row=1 found=1 set=0 change=2\n"));
}

static void keyserve_the_shell_is_the_configured_script(ctest_t *test) {
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_screen_fetch(test, "/keys/shell.js", 200);
    CHECK(test, keyserve_kit_says(client, "Content-Type: text/javascript; charset=utf-8\r\n"));
    CHECK(test, core_str_eq(keyserve_kit_body(client), core_str_from_cstr("export const shell = 1;")));
}

static void keyserve_without_a_writer_or_a_shell_there_is_no_such_address(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    keyserve_kit_driver.config.screen.write = NULL;
    for (size_t index = 0; index < 2; index++) keyserve_screen_check_nothing(test, keyserve_screen_fetch(test, SCREENS[index], 404));
    (void)keyserve_screen_fetch(test, "/keys/shell.js", 200);
    keyserve_kit_driver.config.shell.len = 0;
    keyserve_screen_check_nothing(test, keyserve_screen_fetch(test, "/keys/shell.js", 404));
    CHECK_EQ_U64(test, keyserve_kit_screen_calls, 0);
}

static void keyserve_a_writer_that_says_no_sends_no_part_of_its_text(ctest_t *test) {
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    keyserve_kit_screen_refuses = true;
    client = keyserve_screen_fetch(test, "/keys/screen", 503);
    keyserve_screen_check_nothing(test, client);
    CHECK(test, !keyserve_kit_says(client, "again="));
    CHECK_EQ_U64(test, keyserve_kit_screen_calls, 1);
}

static void keyserve_a_text_that_fills_the_room_is_sent_and_one_byte_more_is_not(ctest_t *test) {
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    keyserve_kit_screen_fill = KEYSERVE_TEXT_BYTES - 1;
    client = keyserve_screen_fetch(test, "/keys/screen", 200);
    CHECK_EQ_U64(test, keyserve_kit_body(client).len, KEYSERVE_TEXT_BYTES - 1);
    CHECK(test, keyserve_kit_says(client, "Content-Length: 40959\r\n"));
    keyserve_kit_screen_fill = KEYSERVE_TEXT_BYTES;
    client = keyserve_screen_fetch(test, "/keys/screen/again", 503);
    keyserve_screen_check_nothing(test, client);
    CHECK(test, !keyserve_kit_says(client, "xx"));
}

static void keyserve_a_book_that_cannot_be_read_gives_no_screen(ctest_t *test) {
    CHECK(test, keyserve_kit_start() && keyserve_kit_damage_book() && keyserve_kit_restart());
    for (size_t index = 0; index < 2; index++) keyserve_screen_check_nothing(test, keyserve_screen_fetch(test, SCREENS[index], 503));
    CHECK_EQ_U64(test, keyserve_kit_screen_calls, 0);
}

static void keyserve_screen_refused_to(ctest_t *test, keyserve_kit_ask ask, uint32_t status) {
    for (size_t index = 0; index < sizeof READS / sizeof READS[0]; index++) {
        ask.target = READS[index];
        keyserve_screen_check_nothing(test, keyserve_screen_asked(test, &ask, status));
    }
    CHECK_EQ_U64(test, keyserve_kit_screen_calls, 0);
}

static void keyserve_only_a_signed_in_owner_gets_a_screen(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/screen");
    CHECK(test, keyserve_kit_start());
    ask.token = NULL;
    keyserve_screen_refused_to(test, ask, 401);
    ask.token = keyserve_kit_other_page_token;
    keyserve_screen_refused_to(test, ask, 401);
    ask.token = keyserve_kit_guest_token;
    keyserve_screen_refused_to(test, ask, 403);
    ask.token = keyserve_kit_service_token;
    keyserve_screen_refused_to(test, ask, 403);
}

static void keyserve_only_this_pages_own_script_gets_a_screen(ctest_t *test) {
    static const char *const sites[] = {NULL, "cross-site", "same-site"};
    keyserve_kit_ask ask = keyserve_kit_get("/keys/screen");
    CHECK(test, keyserve_kit_start());
    for (size_t index = 0; index < sizeof sites / sizeof sites[0]; index++) {
        ask.fetch_site = sites[index];
        keyserve_screen_refused_to(test, ask, 403);
    }
    ask = keyserve_kit_get("/keys/screen");
    ask.origin = "https://media.example.com";
    keyserve_screen_refused_to(test, ask, 403);
    ask = keyserve_kit_get("/keys/screen");
    ask.fetch_site = "none";
    (void)keyserve_screen_asked(test, &ask, 200);
}

static void keyserve_reading_is_not_limited_and_changes_still_are(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/9", NULL);
    CHECK(test, keyserve_kit_start());
    ask.length = "28";
    for (uint32_t round = 0; round < 30; round++) CHECK_EQ_U64(test, keyserve_kit_told(&ask), 409);
    for (size_t index = 0; index < sizeof READS / sizeof READS[0]; index++) (void)keyserve_screen_fetch(test, READS[index], 200);
    ask = keyserve_kit_put("/keys/1/0", CURRENT);
    (void)keyserve_screen_asked(test, &ask, 429);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
}

static void keyserve_no_value_reaches_the_writer_or_the_answer(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", PREVIOUS);
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    ask = keyserve_kit_put("/keys/1/1", CURRENT);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    CHECK(test, keyserve_kit_holds(1, CURRENT) && keyserve_kit_stored(PREVIOUS) == 1);
    for (size_t index = 0; index < 2; index++) {
        (void)keyserve_screen_fetch(test, SCREENS[index], 200);
        CHECK(test, keyserve_kit_screen_seen_len > 0);
        CHECK_EQ_U64(test, keyserve_kit_runs(keyserve_kit_screen_seen, keyserve_kit_screen_seen_len, core_str_from_cstr(CURRENT)), 0);
        CHECK_EQ_U64(test, keyserve_kit_runs(keyserve_kit_screen_seen, keyserve_kit_screen_seen_len, core_str_from_cstr(PREVIOUS)), 0);
    }
    CHECK_EQ_U64(test, keyserve_kit_leaks(CURRENT), 0);
    CHECK_EQ_U64(test, keyserve_kit_leaks(PREVIOUS), 0);
}

static void keyserve_every_status_carries_the_whole_policy(ctest_t *test) {
    static char wide[8300];
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", "short");
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    (void)keyserve_screen_asked(test, &ask, 422);
    ask.type = NULL;
    (void)keyserve_screen_asked(test, &ask, 415);
    ask = keyserve_kit_put("/keys/1/0", NULL);
    (void)keyserve_screen_asked(test, &ask, 411);
    ask.length = "1025";
    (void)keyserve_screen_asked(test, &ask, 413);
    ask = keyserve_kit_put("/keys/1/7", CURRENT);
    (void)keyserve_screen_asked(test, &ask, 409);
    ask = keyserve_kit_get("/keys/list");
    ask.length = "0";
    (void)keyserve_screen_asked(test, &ask, 400);
    (void)keyserve_screen_fetch(test, "/keys/nothing", 404);
    (void)keyserve_screen_fetch(test, "/keys/1/0", 405);
    memset(wide, 'q', sizeof wide);
    client = keyserve_kit_connect(wide, sizeof wide);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 431);
    CHECK(test, keyserve_kit_says(client, POLICY));
}

CTEST_SUITE("keyserve_screen", {"the_screen_is_what_write_makes_of_the_view", keyserve_the_screen_is_what_write_makes_of_the_view},
            {"the_shell_is_the_configured_script", keyserve_the_shell_is_the_configured_script},
            {"without_a_writer_or_a_shell_there_is_no_such_address", keyserve_without_a_writer_or_a_shell_there_is_no_such_address},
            {"a_writer_that_says_no_sends_no_part_of_its_text", keyserve_a_writer_that_says_no_sends_no_part_of_its_text},
            {"a_text_that_fills_the_room_is_sent_and_one_byte_more_is_not",
             keyserve_a_text_that_fills_the_room_is_sent_and_one_byte_more_is_not},
            {"a_book_that_cannot_be_read_gives_no_screen", keyserve_a_book_that_cannot_be_read_gives_no_screen},
            {"only_a_signed_in_owner_gets_a_screen", keyserve_only_a_signed_in_owner_gets_a_screen},
            {"only_this_pages_own_script_gets_a_screen", keyserve_only_this_pages_own_script_gets_a_screen},
            {"reading_is_not_limited_and_changes_still_are", keyserve_reading_is_not_limited_and_changes_still_are},
            {"no_value_reaches_the_writer_or_the_answer", keyserve_no_value_reaches_the_writer_or_the_answer},
            {"every_status_carries_the_whole_policy", keyserve_every_status_carries_the_whole_policy})
