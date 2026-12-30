#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

enum { TURNS = 8 };

static const char HANDSHAKE[] =
    "/hooks/page?hub.mode=subscribe&hub.verify_token=fixture-page-token-0001&hub.challenge=abc";
static const unsigned char HALF[] = {'G', 'E', 'T', ' ', '/'};

static fixture_client_t *fresh;
static fixture_client_t *waits;

static void turn_shut(void) {
    drv port = hookserve_driver(&fixture_driver);
    drv_turn turn = {.starts = evhost_starts(&fixture_host), .shut = true};
    port.turn(port.self, &turn);
}

static bool one_waits_silent(void) {
    fresh = hookserve_test_connect(HALF, 0);
    if (fresh == NULL || !hookserve_test_settle(TURNS)) return false;
    return fresh->accepted && !fresh->closed;
}

static bool two_ask_while_shut(void) {
    waits = hookserve_test_get(HANDSHAKE);
    if (waits == NULL) return false;
    memcpy(fresh->given, waits->given, waits->given_len);
    fresh->given_len = waits->given_len;
    turn_shut();
    return true;
}

static bool may_change(void) {
    drv port = hookserve_driver(&fixture_driver);
    return port.rests(port.self) && port.calm(port.self);
}

static bool the_next_takes(drv_open left) {
    hookserve_config config = fixture_driver.config;
    if (!hookserve_init(&fixture_driver, &config)) return false;
    hookserve_take_over(&fixture_driver, left);
    return hookserve_test_settle(TURNS);
}

static void hookserve_over_a_silent_connection_goes_on_with_the_next(ctest_t *test) {
    const hookserve *driver = &fixture_driver;
    drv_open left;
    CHECK(test, hookserve_test_start() && one_waits_silent() && two_ask_while_shut());
    CHECK(test, !waits->accepted);
    CHECK_EQ_U64(test, fresh->taken, 0);
    CHECK(test, may_change());
    left = hookserve_still_open(driver);
    CHECK(test, left.fresh != 0);
    CHECK_EQ_U64(test, left.answered, 0);
    CHECK(test, the_next_takes(left));
    CHECK_EQ_U64(test, hookserve_test_status(fresh), 200);
    CHECK_EQ_U64(test, hookserve_test_status(waits), 200);
}

static void hookserve_over_half_a_request_is_waited_for(ctest_t *test) {
    const hookserve *driver = &fixture_driver;
    drv port = hookserve_driver(&fixture_driver);
    CHECK(test, hookserve_test_start() && one_waits_silent());
    CHECK(test, port.calm(driver));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, hookserve_test_settle(TURNS));
    CHECK(test, !port.calm(driver) && !port.rests(driver));
    CHECK_EQ_U64(test, hookserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
}

static const uint8_t HOOK_BODY[] = "{\"object\":\"page\",\"entry\":[]}";
static const char INSTAGRAM_HANDSHAKE[] =
    "/hooks/instagram?hub.mode=subscribe&hub.verify_token=fixture-instagram-token-0001&hub.challenge=beta";

static bool feed_get(fixture_client_t *client, const char *target) {
    fixture_client_t *built = hookserve_test_get(target);
    if (built == NULL || built->given_len > sizeof client->given) return false;
    memcpy(client->given, built->given, built->given_len);
    client->given_len = built->given_len;
    return true;
}

static void hookserve_over_half_a_body_is_waited_for(ctest_t *test) {
    const hookserve *driver = &fixture_driver;
    drv port = hookserve_driver(&fixture_driver);
    hooks_bytes_t body = {HOOK_BODY, sizeof HOOK_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    size_t rest;
    CHECK(test, hookserve_test_start());
    fresh = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, fresh != NULL && fresh->more_len > 2u);
    rest = fresh->more_len - 2u;
    fresh->more_len = 2u;
    CHECK(test, hookserve_test_settle(TURNS) && driver->slots[0].phase == HOOKSERVE_PHASE_BODY);
    CHECK(test, !port.calm(driver) && !port.rests(driver) && hookserve_still_open(driver).fresh == 0);
    turn_shut();
    CHECK(test, !fresh->closed);
    fresh->more_len = rest;
    CHECK(test, hookserve_test_settle(TURNS) && hookserve_test_status(fresh) == 200);
    CHECK(test, fixture_book.hooks == 1 && fresh->closed && may_change());
}

static void hookserve_over_a_slow_answer_holds_the_exchange(ctest_t *test) {
    const hookserve *driver = &fixture_driver;
    drv port = hookserve_driver(&fixture_driver);
    hooks_bytes_t body = {HOOK_BODY, sizeof HOOK_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    CHECK(test, hookserve_test_start());
    fresh = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, fresh != NULL);
    fresh->window = 1;
    CHECK(test, hookserve_test_settle(TURNS) && driver->slots[0].phase == HOOKSERVE_PHASE_SENDING && driver->slots[0].blocked);
    CHECK(test, !port.calm(driver) && !port.rests(driver) && hookserve_still_open(driver).fresh == 0 && fixture_book.hooks == 1);
    turn_shut();
    CHECK(test, !fresh->closed);
    fresh->window = FIXTURE_OUT_BYTES;
    CHECK(test, hookserve_test_settle(TURNS) && hookserve_test_status(fresh) == 200);
    CHECK(test, fixture_book.hooks == 1 && fresh->closed && may_change());
}

static void hookserve_over_two_fresh_connections_keep_their_own_answers(ctest_t *test) {
    fixture_client_t *other;
    drv_open left;
    CHECK(test, hookserve_test_start());
    fresh = hookserve_test_connect(HALF, 0);
    other = hookserve_test_connect(HALF, 0);
    CHECK(test, fresh != NULL && other != NULL && hookserve_test_settle(TURNS));
    left = hookserve_still_open(&fixture_driver);
    CHECK(test, left.fresh == 3u && may_change() && the_next_takes(left));
    CHECK(test, feed_get(fresh, HANDSHAKE) && feed_get(other, INSTAGRAM_HANDSHAKE) && hookserve_test_settle(TURNS));
    CHECK(test, hookserve_test_status(fresh) == 200 && hookserve_test_says(fresh, "abc") && !hookserve_test_says(fresh, "beta"));
    CHECK(test, hookserve_test_status(other) == 200 && hookserve_test_says(other, "beta") && !hookserve_test_says(other, "abc"));
}

CTEST_SUITE("hookserve_over", {"a_silent_connection_goes_on_with_the_next", hookserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_waited_for", hookserve_over_half_a_request_is_waited_for},
            {"half_a_body_is_waited_for", hookserve_over_half_a_body_is_waited_for},
            {"a_slow_answer_holds_the_exchange", hookserve_over_a_slow_answer_holds_the_exchange},
            {"two_fresh_connections_keep_their_own_answers", hookserve_over_two_fresh_connections_keep_their_own_answers})
