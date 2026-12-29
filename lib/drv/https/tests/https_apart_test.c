#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/store_kit.h"

enum { BOTS = 3, TEST = 0, LIVE = 1, STAFF = 2, LIVE_ONLY = 1, SLOW_MS = 300 };

static const char BOT_ONE[] = "123456:made-up-made-up-made-up-made-up-one";
static const char BOT_ONE_AGAIN[] = "123456:other-other-other-other-other-other";
static const char BOT_TWO[] = "2345678:second-second-second-second-second";
static const char BOT_THREE[] = "34567890:third-third-third-third-third-thi";
static const char NO_LINES[] = "OTHER_LINE=nothing-of-this-table\n";
static const char LIVE_IN_FILE[] = "BOT_LIVE=123456:other-other-other-other-other-other\nBOT_LIVE_HOSTS=alpha.example\n";
static const char TEST_IN_FILE[] = "BOT_TEST=123456:other-other-other-other-other-other\nBOT_TEST_HOSTS=alpha.example\n";

static const keybook_rule RULES[BOTS] = {
    {.number = 1, .name = "BOT_TEST", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .account = KEYBOOK_ACCOUNT_TEST, .service = "Bot", .title = "Token", .hint = ""},
    {.number = 2, .name = "BOT_LIVE", .host_count = 1, .hosts = {"alpha.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .account = KEYBOOK_ACCOUNT_LIVE, .service = "Bot", .title = "Token", .hint = ""},
    {.number = 3, .name = "BOT_STAFF", .host_count = 1, .hosts = {"beta.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .account = KEYBOOK_ACCOUNT_STAFF, .service = "Bot", .title = "Token", .hint = ""}};

static fx_template path_part;
static fx_template auth_part;

static made_entry entry(const char *path, const char *value) {
    return (made_entry){.path = path, .value = value, .version = 1, .there = true};
}

static bool start_with(const keybook_rule *served, size_t count, const char *credentials) {
    if (!https_kit_start(served, count, credentials)) return false;
    secrets_keys_apart(&fx_secrets, RULES, BOTS);
    https_kit_made.entries[TEST] = entry("bot-test", BOT_TWO);
    https_kit_made.entries[LIVE] = entry("bot-live", BOT_ONE);
    https_kit_made.entries[STAFF] = entry("bot-staff", BOT_THREE);
    return true;
}

static bool start(void) { return start_with(RULES, BOTS, NO_LINES); }

static bool ask(const char *host, const char *name, const char *body) {
    const fx_script script = fx_ok(200, body);
    fx_call call = fx_get(host, 1);
    call.auth = fx_secret(&auth_part, name);
    return https_fx_serve(&call, &script);
}

static bool sent(const char *host, const char *name, const char *key) {
    if (!ask(host, name, "{}") || !fx_answer_is(FIRST, HTTPS_ANSWERED, 1)) return false;
    return core_str_eq(fx_wire.authorization, https_fx_text(key));
}

static bool no_bot_held(void) {
    return https_kit_nothing_held(BOT_ONE) && https_kit_nothing_held(BOT_ONE_AGAIN) && https_kit_nothing_held(BOT_TWO) &&
           https_kit_nothing_held(BOT_THREE);
}

static bool unsent_with(const char *host, const char *name, uint8_t outcome) {
    const uint32_t before = fx_wire.exchanges;
    if (!ask(host, name, "{}") || !fx_answer_is(FIRST, outcome, 0)) return false;
    return fx_wire.exchanges == before && no_bot_held();
}

static bool not_sent(const char *host, const char *name) { return unsent_with(host, name, HTTPS_NO_SECRET); }

static bool waits(const char *host, const char *name) { return unsent_with(host, name, HTTPS_KEY_AWAY); }

static void t_the_live_bot_in_the_test_entry_sends_nothing(ctest_t *test) {
    CHECK(test, start());
    https_kit_made.entries[TEST].value = BOT_ONE_AGAIN;
    CHECK(test, not_sent("alpha.example", "BOT_TEST"));
    CHECK(test, sent("alpha.example", "BOT_LIVE", BOT_ONE));
    CHECK(test, sent("beta.example", "BOT_STAFF", BOT_THREE));
    https_kit_made.entries[TEST].value = BOT_TWO;
    CHECK(test, sent("alpha.example", "BOT_TEST", BOT_TWO));
    CHECK(test, no_bot_held());
}

static void t_the_staff_bot_gives_way_to_a_bot_of_another_host(ctest_t *test) {
    CHECK(test, start());
    https_kit_made.entries[STAFF].value = BOT_ONE_AGAIN;
    CHECK(test, not_sent("beta.example", "BOT_STAFF"));
    https_kit_made.entries[LIVE].value = BOT_THREE;
    CHECK(test, sent("beta.example", "BOT_STAFF", BOT_ONE_AGAIN));
    https_kit_made.entries[TEST].value = BOT_ONE;
    CHECK(test, not_sent("beta.example", "BOT_STAFF"));
    CHECK(test, sent("alpha.example", "BOT_TEST", BOT_ONE));
}

static void t_a_request_asks_once_for_each_of_the_three(ctest_t *test) {
    const fx_script script = fx_ok(200, "{}");
    fx_call call;
    CHECK(test, start());
    call = fx_get("beta.example", 1);
    call.path = fx_secret(&path_part, "BOT_STAFF");
    call.auth = fx_secret(&auth_part, "BOT_STAFF");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_kit_made.asked[MADE_VALUE], BOTS);
    https_kit_made.entries[LIVE].deleted = true;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_kit_made.asked[MADE_VALUE], 2 * BOTS);
}

static void t_a_bot_that_is_not_there_is_no_obstacle(ctest_t *test) {
    CHECK(test, start());
    https_kit_made.entries[LIVE].value = "";
    CHECK(test, sent("alpha.example", "BOT_TEST", BOT_TWO));
    https_kit_made.entries[TEST].deleted = true;
    CHECK(test, sent("beta.example", "BOT_STAFF", BOT_THREE));
    CHECK(test, no_bot_held());
}

static void t_a_bot_the_store_cannot_answer_for_stops_the_request(ctest_t *test) {
    CHECK(test, start());
    https_kit_made.entries[LIVE].refused = true;
    fx_lines_begin();
    CHECK(test, not_sent("alpha.example", "BOT_TEST"));
    CHECK(test, strstr(fx_lines_end(), "gave no BOT_LIVE (it refuses us)") != NULL);
    CHECK(test, start());
    https_kit_made.slow_ms = SLOW_MS;
    fx_lines_begin();
    CHECK(test, waits("beta.example", "BOT_STAFF"));
    CHECK(test, strstr(fx_lines_end(), "gave no BOT_LIVE (no answer)") != NULL);
}

static void t_the_live_bot_asks_for_no_other(ctest_t *test) {
    CHECK(test, start());
    https_kit_made.entries[TEST].refused = true;
    https_kit_made.entries[STAFF].refused = true;
    CHECK(test, sent("alpha.example", "BOT_LIVE", BOT_ONE));
    CHECK_EQ_U64(test, https_kit_made.asked[MADE_VALUE], 1);
    CHECK(test, not_sent("beta.example", "BOT_STAFF"));
    CHECK(test, no_bot_held());
}

static void t_a_live_token_that_cannot_be_read_stops_the_test_post(ctest_t *test) {
    CHECK(test, start());
    https_kit_made.entries[TEST].value = BOT_ONE;
    https_kit_made.entries[LIVE].value = " 123456:made-up-made-up-made-up-made-up-one";
    fx_lines_begin();
    CHECK(test, not_sent("alpha.example", "BOT_TEST"));
    CHECK(test, strstr(fx_lines_end(), "gave no BOT_LIVE (its value has not the form of this key)") != NULL);
    CHECK(test, not_sent("beta.example", "BOT_STAFF"));
}

static void t_a_token_fetched_to_compare_keeps_to_its_host(ctest_t *test) {
    const fx_script script = fx_ok(200, "{}");
    const uint32_t before = fx_wire.exchanges;
    fx_call call;
    CHECK(test, start());
    call = fx_get("beta.example", 1);
    call.path = fx_secret(&path_part, "BOT_STAFF");
    call.auth = fx_secret(&auth_part, "BOT_LIVE");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_SECRET, 0));
    CHECK(test, fx_wire.exchanges == before && no_bot_held());
}

static void t_a_key_of_the_file_counts_too(ctest_t *test) {
    CHECK(test, start_with(RULES, BOTS, LIVE_IN_FILE));
    https_kit_made.entries[LIVE].deleted = true;
    https_kit_made.entries[TEST].value = BOT_ONE;
    CHECK(test, not_sent("alpha.example", "BOT_TEST"));
    CHECK(test, start_with(&RULES[LIVE], LIVE_ONLY, TEST_IN_FILE));
    CHECK(test, not_sent("alpha.example", "BOT_TEST"));
    https_kit_made.entries[LIVE].value = BOT_THREE;
    CHECK(test, sent("alpha.example", "BOT_TEST", BOT_ONE_AGAIN));
}

static void t_a_bot_there_is_no_room_for_stops_the_request(ctest_t *test) {
    CHECK(test, start());
    fx_driver.fetched_count = HTTPS_STORE_KEYS - BOTS;
    CHECK(test, sent("beta.example", "BOT_STAFF", BOT_THREE));
    fx_driver.fetched_count = HTTPS_STORE_KEYS - BOTS + 1;
    CHECK(test, not_sent("beta.example", "BOT_STAFF"));
}

static void t_an_answer_with_another_bot_of_the_table_is_dropped(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, ask("beta.example", "BOT_STAFF", "{\"part\":\"second-second-second\"}"));
    CHECK(test, fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1));
    CHECK(test, fx_answer_tail(FIRST).len == 0 && no_bot_held());
}

CTEST_SUITE("https_apart",
            {"the_live_bot_in_the_test_entry_sends_nothing", t_the_live_bot_in_the_test_entry_sends_nothing},
            {"the_staff_bot_gives_way_to_a_bot_of_another_host", t_the_staff_bot_gives_way_to_a_bot_of_another_host},
            {"a_request_asks_once_for_each_of_the_three", t_a_request_asks_once_for_each_of_the_three},
            {"a_bot_that_is_not_there_is_no_obstacle", t_a_bot_that_is_not_there_is_no_obstacle},
            {"the_live_bot_asks_for_no_other", t_the_live_bot_asks_for_no_other},
            {"a_bot_the_store_cannot_answer_for_stops_the_request", t_a_bot_the_store_cannot_answer_for_stops_the_request},
            {"a_live_token_that_cannot_be_read_stops_the_test_post", t_a_live_token_that_cannot_be_read_stops_the_test_post},
            {"a_token_fetched_to_compare_keeps_to_its_host", t_a_token_fetched_to_compare_keeps_to_its_host},
            {"a_key_of_the_file_counts_too", t_a_key_of_the_file_counts_too},
            {"a_bot_there_is_no_room_for_stops_the_request", t_a_bot_there_is_no_room_for_stops_the_request},
            {"an_answer_with_another_bot_of_the_table_is_dropped", t_an_answer_with_another_bot_of_the_table_is_dropped})
