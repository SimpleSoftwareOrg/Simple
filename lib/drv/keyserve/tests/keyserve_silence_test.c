#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char MARK[] = "zq7Marked-Value-kX93-pLw52-vTn";
static const char NEXT[] = "zq8Another-Mark-jY46-rBd81-hSg";

static void keyserve_check_silent(ctest_t *test) {
    CHECK_EQ_U64(test, keyserve_kit_leaks(MARK), 0);
    CHECK_EQ_U64(test, keyserve_kit_leaks(NEXT), 0);
    CHECK(test, keyserve_kit_slots_clean());
}

static void keyserve_silent_step(ctest_t *test, const keyserve_kit_ask *ask, uint32_t status) {
    CHECK_EQ_U64(test, keyserve_kit_told(ask), status);
    keyserve_check_silent(test);
}

static void keyserve_the_search_finds_a_value_where_one_is(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_kit_leaks(MARK), 0);
    memcpy(keyserve_kit_driver.slots[2].body + 100, MARK, 8);
    CHECK_EQ_U64(test, keyserve_kit_leaks(MARK), 1);
    CHECK(test, !keyserve_kit_slots_clean());
    memset(keyserve_kit_driver.slots[2].body, 0, sizeof keyserve_kit_driver.slots[2].body);
    keyserve_kit_say(NULL, true, core_str_from_cstr(MARK));
    CHECK(test, keyserve_kit_leaks(MARK) == sizeof MARK - 8);
}

static void keyserve_a_marked_value_is_only_in_the_store(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", MARK);
    CHECK(test, keyserve_kit_start());
    keyserve_silent_step(test, &ask, 200);
    CHECK_EQ_U64(test, keyserve_kit_stored(MARK), 1);
    ask = keyserve_kit_put("/keys/2/1", NEXT);
    keyserve_silent_step(test, &ask, 200);
    CHECK(test, keyserve_kit_stored(MARK) == 1 && keyserve_kit_stored(NEXT) == 1);
    ask = keyserve_kit_post("/keys/2/2/back");
    keyserve_silent_step(test, &ask, 200);
    CHECK(test, keyserve_kit_holds(2, MARK));
    ask = keyserve_kit_get("/keys/list");
    keyserve_silent_step(test, &ask, 200);
    ask = keyserve_kit_post("/keys/2/3/remove");
    keyserve_silent_step(test, &ask, 200);
    CHECK_EQ_U64(test, keyserve_kit_stored(MARK) + keyserve_kit_stored(NEXT), 0);
    CHECK(test, keyserve_kit_restart());
    keyserve_check_silent(test);
}

static void keyserve_a_refused_value_is_nowhere(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", MARK);
    CHECK(test, keyserve_kit_start());
    ask.token = keyserve_kit_guest_token;
    keyserve_silent_step(test, &ask, 403);
    ask.token = keyserve_kit_owner_token;
    ask.type = "text/html";
    keyserve_silent_step(test, &ask, 415);
    ask.type = "text/plain";
    ask.length = "29";
    keyserve_silent_step(test, &ask, 400);
    ask = keyserve_kit_put("/keys/2/9", MARK);
    keyserve_silent_step(test, &ask, 409);
    ask = keyserve_kit_put("/keys/2/0", "zq7Marked-Value-kX93-pLw52-vTn with a space");
    keyserve_silent_step(test, &ask, 422);
    ask = keyserve_kit_put("/keys/2/0", MARK);
    CHECK(test, keyserve_kit_key_fault(SIMFS_FAULT_NO_SPACE, 0));
    keyserve_silent_step(test, &ask, 503);
    CHECK_EQ_U64(test, keyserve_kit_stored(MARK), 0);
}

static void keyserve_a_value_in_the_address_or_a_field_is_nowhere(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/zq7Marked-Value-kX93-pLw52-vTn", NEXT);
    CHECK(test, keyserve_kit_start());
    keyserve_silent_step(test, &ask, 404);
    ask = keyserve_kit_put("/keys/2/0", NEXT);
    ask.extra = "X-Value: zq7Marked-Value-kX93-pLw52-vTn\r\n";
    ask.type = NULL;
    keyserve_silent_step(test, &ask, 415);
}

static void keyserve_a_cut_value_is_nowhere(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", MARK);
    keyserve_kit_client *client;
    ask.length = "31";
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK(test, keyserve_kit_leaks(MARK) > 0);
    client->gone = true;
    CHECK(test, keyserve_kit_settle(1) && client->closed);
    keyserve_check_silent(test);
}

static void keyserve_a_drained_or_late_value_is_nowhere(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", MARK);
    keyserve_kit_client *client;
    ask.length = "31";
    ask.type = "text/html";
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK(test, keyserve_kit_feed(client, MARK, sizeof MARK - 1u) && keyserve_kit_settle(1) && !client->closed);
    keyserve_check_silent(test);
    ask = keyserve_kit_put("/keys/2/0", MARK);
    ask.length = "31";
    CHECK(test, keyserve_kit_send(&ask) != NULL && keyserve_kit_settle(1));
    keyserve_kit_wait(10000);
    CHECK(test, keyserve_kit_settle(1));
    keyserve_check_silent(test);
}

static void keyserve_check_unread_answer(ctest_t *test, const keyserve_kit_ask *ask) {
    keyserve_kit_client *client = keyserve_kit_send(ask);
    CHECK(test, client != NULL);
    client->window = 0;
    CHECK(test, keyserve_kit_settle(1) && !client->closed);
    CHECK_EQ_U64(test, keyserve_kit_driver.slots[0].phase, KEYSERVE_SENDING);
    keyserve_check_silent(test);
    client->gone = true;
    CHECK(test, keyserve_kit_settle(1) && client->closed);
}

static void keyserve_a_value_is_gone_before_the_answer_is_read(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", MARK);
    CHECK(test, keyserve_kit_start());
    ask.type = "text/html";
    keyserve_check_unread_answer(test, &ask);
    ask.type = "text/plain";
    keyserve_check_unread_answer(test, &ask);
    CHECK_EQ_U64(test, keyserve_kit_stored(MARK), 1);
    keyserve_check_unread_answer(test, &ask);
    ask = keyserve_kit_put("/keys/2/1", MARK);
    keyserve_check_unread_answer(test, &ask);
}

static void keyserve_a_value_that_came_with_the_head_leaves_the_head(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", MARK);
    ask.length = "31";
    CHECK(test, keyserve_kit_start());
    CHECK(test, keyserve_kit_send(&ask) != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_driver.slots[0].phase, KEYSERVE_BODY);
    CHECK(test, keyserve_kit_slots_clean());
    CHECK_EQ_U64(test, keyserve_kit_leaks(MARK), sizeof MARK - 8);
}

static void keyserve_operator_lines_hold_a_name_and_a_result(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", MARK);
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 409);
    ask = keyserve_kit_put("/keys/2/1", NEXT);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    ask = keyserve_kit_post("/keys/2/2/back");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    ask = keyserve_kit_post("/keys/2/3/remove");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    CHECK(test, strcmp(keyserve_kit_lines(), "I keyserve: ALPHA_TOKEN: set\nI keyserve: ALPHA_TOKEN: set\n"
                                             "I keyserve: ALPHA_TOKEN: previous value brought back\n"
                                             "I keyserve: ALPHA_TOKEN: removed\n") == 0);
}

CTEST_SUITE("keyserve_silence", {"the_search_finds_a_value_where_one_is", keyserve_the_search_finds_a_value_where_one_is},
            {"a_marked_value_is_only_in_the_store", keyserve_a_marked_value_is_only_in_the_store},
            {"a_refused_value_is_nowhere", keyserve_a_refused_value_is_nowhere},
            {"a_value_in_the_address_or_a_field_is_nowhere", keyserve_a_value_in_the_address_or_a_field_is_nowhere},
            {"a_cut_value_is_nowhere", keyserve_a_cut_value_is_nowhere},
            {"a_drained_or_late_value_is_nowhere", keyserve_a_drained_or_late_value_is_nowhere},
            {"a_value_is_gone_before_the_answer_is_read", keyserve_a_value_is_gone_before_the_answer_is_read},
            {"a_value_that_came_with_the_head_leaves_the_head", keyserve_a_value_that_came_with_the_head_leaves_the_head},
            {"operator_lines_hold_a_name_and_a_result", keyserve_operator_lines_hold_a_name_and_a_result})
