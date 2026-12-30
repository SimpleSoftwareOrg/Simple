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
    return port.rests(port.self) && port.calm(port.self, DRV_WAITS);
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
    CHECK(test, port.calm(driver, DRV_WAITS));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, hookserve_test_settle(TURNS));
    CHECK(test, !port.calm(driver, DRV_WAITS) && !port.rests(driver));
    CHECK_EQ_U64(test, hookserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
}

static void hookserve_over_half_a_request_is_closed_when_nobody_waits_for_it(ctest_t *test) {
    drv port = hookserve_driver(&fixture_driver);
    CHECK(test, hookserve_test_start() && one_waits_silent());
    port.let_go(port.self, DRV_WAITS_FOR_NO_ANSWER);
    CHECK(test, !fresh->closed);
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, hookserve_test_settle(TURNS));
    port.let_go(port.self, DRV_WAITS);
    CHECK(test, !fresh->closed && port.calm(port.self, DRV_WAITS_FOR_NO_REQUEST));
    port.let_go(port.self, DRV_WAITS_FOR_NO_REQUEST);
    CHECK(test, fresh->closed && may_change());
}

CTEST_SUITE("hookserve_over", {"a_silent_connection_goes_on_with_the_next", hookserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_closed_when_nobody_waits_for_it", hookserve_over_half_a_request_is_closed_when_nobody_waits_for_it},
            {"half_a_request_is_waited_for", hookserve_over_half_a_request_is_waited_for})
