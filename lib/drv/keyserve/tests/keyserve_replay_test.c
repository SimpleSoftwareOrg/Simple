#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char FIRST[] = "alpha-first-value-0123456789";
static const char SECOND[] = "alpha-second-value-987654321";

static char recorded_run[KEYSERVE_RUN_SIGNS + 1];

static bool keyserve_record_run(void) {
    memcpy(recorded_run, keyserve_kit_driver.run, KEYSERVE_RUN_SIGNS);
    return recorded_run[0] != 0;
}

static uint32_t keyserve_replay(const char *target, const char *value) {
    keyserve_kit_ask ask = keyserve_kit_put(target, value);
    ask.run = recorded_run;
    return keyserve_kit_told(&ask);
}

static void keyserve_check_nothing_set(ctest_t *test) {
    CHECK_EQ_U64(test, keyserve_kit_value(1).len, 0);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
    CHECK_EQ_U64(test, keyserve_kit_leaks(FIRST) + keyserve_kit_leaks(SECOND), 0);
}

static void keyserve_a_recorded_request_does_nothing_after_a_lost_book(ctest_t *test) {
    CHECK(test, keyserve_kit_start() && keyserve_record_run());
    CHECK_EQ_U64(test, keyserve_replay("/keys/1/0", FIRST), 200);
    CHECK_EQ_U64(test, keyserve_replay("/keys/1/1", SECOND), 200);
    CHECK(test, keyserve_kit_lose_book() && keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_replay("/keys/1/0", FIRST), 409);
    CHECK_EQ_U64(test, keyserve_replay("/keys/1/1", SECOND), 409);
    keyserve_check_nothing_set(test);
    CHECK(test, keyserve_record_run());
    CHECK_EQ_U64(test, keyserve_replay("/keys/1/0", SECOND), 200);
}

static bool keyserve_list_names_the_run(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/list");
    const keyserve_kit_client *client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(2));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 200);
    return keyserve_kit_says(client, recorded_run);
}

static void keyserve_each_start_draws_another_run(ctest_t *test) {
    CHECK(test, keyserve_kit_start() && keyserve_record_run());
    CHECK(test, keyserve_list_names_the_run(test));
    CHECK(test, keyserve_kit_restart());
    CHECK(test, memcmp(recorded_run, keyserve_kit_driver.run, KEYSERVE_RUN_SIGNS) != 0);
    CHECK(test, !keyserve_list_names_the_run(test));
}

static void keyserve_one_wrong_sign_of_the_run_is_a_conflict(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    for (size_t place = 0; place < KEYSERVE_RUN_SIGNS; place += 31) {
        CHECK(test, keyserve_record_run());
        recorded_run[place] = recorded_run[place] == '0' ? '1' : '0';
        CHECK_EQ_U64(test, keyserve_replay("/keys/1/0", FIRST), 409);
    }
    recorded_run[0] = 'x';
    CHECK_EQ_U64(test, keyserve_replay("/keys/1/0", FIRST), 404);
    recorded_run[0] = 0;
    CHECK_EQ_U64(test, keyserve_replay("/keys/1/0", FIRST), 404);
    keyserve_check_nothing_set(test);
}

static void keyserve_a_wrong_run_is_refused_before_the_body(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", NULL);
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start() && keyserve_record_run());
    recorded_run[5] = recorded_run[5] == '0' ? '1' : '0';
    ask.run = recorded_run;
    ask.length = "28";
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 409);
}

CTEST_SUITE("keyserve_replay",
            {"a_recorded_request_does_nothing_after_a_lost_book", keyserve_a_recorded_request_does_nothing_after_a_lost_book},
            {"each_start_draws_another_run", keyserve_each_start_draws_another_run},
            {"one_wrong_sign_of_the_run_is_a_conflict", keyserve_one_wrong_sign_of_the_run_is_a_conflict},
            {"a_wrong_run_is_refused_before_the_body", keyserve_a_wrong_run_is_refused_before_the_body})
