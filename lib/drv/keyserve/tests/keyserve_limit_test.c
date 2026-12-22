#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char VALUE[] = "alpha-first-value-0123456789";
static const char OTHER[] = "alpha-second-value-987654321";

static keyserve_kit_ask keyserve_nth_change(uint32_t change, char *target) {
    static const char front[] = "/keys/1/";
    size_t place = sizeof front - 1u;
    memcpy(target, front, sizeof front);
    if (change >= 10) target[place++] = (char)('0' + change / 10);
    target[place++] = (char)('0' + change % 10);
    target[place] = 0;
    return keyserve_kit_put(target, change % 2 == 0 ? VALUE : OTHER);
}

static void keyserve_a_person_makes_ten_changes_in_ten_minutes(ctest_t *test) {
    char target[16];
    keyserve_kit_ask ask;
    CHECK(test, keyserve_kit_start());
    for (uint32_t change = 0; change < 10; change++) {
        ask = keyserve_nth_change(change, target);
        CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    }
    ask = keyserve_nth_change(10, target);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 429);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 10);
    ask.token = keyserve_kit_second_token;
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    keyserve_kit_wait(599999);
    ask = keyserve_nth_change(11, target);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 429);
    keyserve_kit_wait(1);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

static void keyserve_two_open_changes_share_the_last_place(ctest_t *test) {
    char target[16];
    keyserve_kit_ask ask;
    keyserve_kit_client *first;
    keyserve_kit_client *second;
    CHECK(test, keyserve_kit_start());
    for (uint32_t change = 0; change < 9; change++) {
        ask = keyserve_nth_change(change, target);
        CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    }
    ask = keyserve_nth_change(9, target);
    ask.length = "28";
    ask.body = NULL;
    first = keyserve_kit_send(&ask);
    ask.target = "/keys/2/0";
    second = keyserve_kit_send(&ask);
    CHECK(test, first != NULL && second != NULL && keyserve_kit_settle(1));
    CHECK(test, keyserve_kit_feed(first, OTHER, sizeof OTHER - 1u) && keyserve_kit_settle(1));
    CHECK(test, keyserve_kit_feed(second, OTHER, sizeof OTHER - 1u) && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(first), 200);
    CHECK_EQ_U64(test, keyserve_kit_status(second), 429);
    CHECK_EQ_U64(test, keyserve_kit_change(2), 0);
}

static void keyserve_a_person_may_be_refused_thirty_times_in_ten_minutes(ctest_t *test) {
    keyserve_kit_ask wrong = keyserve_kit_put("/keys/1/0", "short");
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", VALUE);
    CHECK(test, keyserve_kit_start());
    for (uint32_t round = 0; round < 30; round++) CHECK_EQ_U64(test, keyserve_kit_told(&wrong), 422);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 429);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
    keyserve_kit_wait(600000);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

static void keyserve_check_slow(ctest_t *test, keyserve_kit_client *client) {
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    if (client == NULL) return;
    keyserve_kit_wait(9999);
    CHECK(test, keyserve_kit_settle(1) && !client->closed);
    keyserve_kit_wait(1);
    CHECK(test, keyserve_kit_settle(1) && client->closed);
    CHECK_EQ_U64(test, keyserve_kit_status(client), 0);
    CHECK(test, keyserve_kit_slots_clean());
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
}

static void keyserve_a_slow_head_and_a_slow_body_are_cut_after_ten_seconds(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", "alpha-first-value");
    ask.length = "28";
    CHECK(test, keyserve_kit_start());
    keyserve_check_slow(test, keyserve_kit_connect("PUT /keys/1/0 HTTP/1.1\r\n", 24));
    keyserve_check_slow(test, keyserve_kit_connect("", 0));
    keyserve_check_slow(test, keyserve_kit_send(&ask));
}

static void keyserve_time_away_is_not_the_clients(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", "alpha-first-value");
    keyserve_kit_client *client;
    ask.length = "28";
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    keyserve_kit_wait(12000);
    keyserve_kit_turn_as(false, 12000);
    CHECK(test, !client->closed);
    CHECK(test, keyserve_kit_feed(client, "-0123456789", 11) && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 200);
}

static void keyserve_a_cut_request_changes_nothing(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", "alpha-first-value");
    keyserve_kit_client *client;
    ask.length = "28";
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_driver.slots[0].received, 17);
    client->gone = true;
    CHECK(test, keyserve_kit_settle(1) && client->closed);
    CHECK_EQ_U64(test, keyserve_kit_status(client), 0);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
    CHECK(test, keyserve_kit_slots_clean());
}

static void keyserve_four_connections_are_served_and_a_fifth_waits(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/list");
    const keyserve_kit_client *held[4];
    const keyserve_kit_client *fifth;
    CHECK(test, keyserve_kit_start());
    for (size_t index = 0; index < 4; index++) held[index] = keyserve_kit_connect("G", 1);
    fifth = keyserve_kit_send(&ask);
    CHECK(test, fifth != NULL && keyserve_kit_settle(2));
    for (size_t index = 0; index < 4; index++) CHECK(test, held[index] != NULL && held[index]->accepted && !held[index]->closed);
    CHECK_EQ_U64(test, keyserve_kit_status(fifth), 0);
    keyserve_kit_wait(10000);
    CHECK(test, keyserve_kit_settle(2));
    CHECK_EQ_U64(test, keyserve_kit_status(fifth), 200);
}

static void keyserve_a_head_over_8192_bytes_is_refused_and_wiped(ctest_t *test) {
    static char filler[8300];
    keyserve_kit_client *client;
    memset(filler, 'q', sizeof filler);
    memcpy(filler, "GET /keys HTTP/1.1\r\nCookie: ", 28);
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_connect(filler, sizeof filler);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 431);
    CHECK(test, keyserve_kit_slots_clean());
    keyserve_kit_wait(2000);
    CHECK(test, keyserve_kit_settle(1) && client->closed);
}

static void keyserve_more_bytes_than_told_are_refused(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", VALUE);
    ask.length = "27";
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 400);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
    CHECK(test, keyserve_kit_slots_clean());
}

static void keyserve_a_client_that_does_not_read_is_cut(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/list");
    keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL);
    client->window = 100;
    CHECK(test, keyserve_kit_settle(1) && !client->closed);
    keyserve_kit_wait(9000);
    client->window = 200;
    CHECK(test, keyserve_kit_settle(1) && !client->closed);
    keyserve_kit_wait(10000);
    CHECK(test, keyserve_kit_settle(1) && client->closed);
    CHECK(test, keyserve_kit_slots_clean());
}

CTEST_SUITE("keyserve_limit", {"a_person_makes_ten_changes_in_ten_minutes", keyserve_a_person_makes_ten_changes_in_ten_minutes},
            {"two_open_changes_share_the_last_place", keyserve_two_open_changes_share_the_last_place},
            {"a_person_may_be_refused_thirty_times_in_ten_minutes", keyserve_a_person_may_be_refused_thirty_times_in_ten_minutes},
            {"a_slow_head_and_a_slow_body_are_cut_after_ten_seconds", keyserve_a_slow_head_and_a_slow_body_are_cut_after_ten_seconds},
            {"time_away_is_not_the_clients", keyserve_time_away_is_not_the_clients},
            {"a_cut_request_changes_nothing", keyserve_a_cut_request_changes_nothing},
            {"four_connections_are_served_and_a_fifth_waits", keyserve_four_connections_are_served_and_a_fifth_waits},
            {"a_head_over_8192_bytes_is_refused_and_wiped", keyserve_a_head_over_8192_bytes_is_refused_and_wiped},
            {"more_bytes_than_told_are_refused", keyserve_more_bytes_than_told_are_refused},
            {"a_client_that_does_not_read_is_cut", keyserve_a_client_that_does_not_read_is_cut})
