#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

enum { TURNS = 8 };

static const unsigned char HALF[] = {'G', 'E', 'T', ' ', '/'};

static keyserve_kit_client *fresh;
static keyserve_kit_client *waits;

static keyserve_kit_client *ask_for_no_page(void) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/unknown");
    return keyserve_kit_send(&ask);
}

static keyserve_kit_client *ask_for_the_page(void) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys");
    return keyserve_kit_send(&ask);
}

static void turn_shut(void) {
    drv port = keyserve_driver(&keyserve_kit_driver);
    drv_turn turn = {.starts = evhost_starts(&keyserve_kit_host), .shut = true};
    port.turn(port.self, &turn);
}

static bool one_waits_silent(void) {
    fresh = keyserve_kit_connect("", 0);
    if (fresh == NULL || !keyserve_kit_settle(TURNS)) return false;
    return fresh->accepted && !fresh->closed;
}

static bool two_ask_while_shut(void) {
    waits = ask_for_the_page();
    if (waits == NULL) return false;
    memcpy(fresh->given, waits->given, waits->given_len);
    fresh->given_len = waits->given_len;
    turn_shut();
    return true;
}

static bool may_change(void) {
    drv port = keyserve_driver(&keyserve_kit_driver);
    return port.rests(port.self) && port.calm(port.self, DRV_WAITS);
}

static bool the_next_takes(drv_open left) {
    keyserve_config config = keyserve_kit_driver.config;
    if (!keyserve_init(&keyserve_kit_driver, &config)) return false;
    keyserve_take_over(&keyserve_kit_driver, left);
    return keyserve_kit_settle(TURNS);
}

static bool waits_answered(void) {
    return waits != NULL && keyserve_kit_settle(TURNS) && waits->out_len > 0 && !waits->closed;
}

static void keyserve_over_a_silent_connection_goes_on_with_the_next(ctest_t *test) {
    const keyserve *driver = &keyserve_kit_driver;
    drv_open left;
    CHECK(test, keyserve_kit_start() && one_waits_silent() && two_ask_while_shut());
    CHECK(test, !waits->accepted);
    CHECK_EQ_U64(test, fresh->taken, 0);
    CHECK(test, may_change());
    left = keyserve_still_open(driver);
    CHECK(test, left.fresh != 0);
    CHECK_EQ_U64(test, left.answered, 0);
    CHECK(test, the_next_takes(left));
    CHECK_EQ_U64(test, keyserve_kit_status(fresh), 200);
    CHECK_EQ_U64(test, keyserve_kit_status(waits), 200);
}

static void keyserve_over_half_a_request_is_waited_for(ctest_t *test) {
    const keyserve *driver = &keyserve_kit_driver;
    drv port = keyserve_driver(&keyserve_kit_driver);
    CHECK(test, keyserve_kit_start() && one_waits_silent());
    CHECK(test, port.calm(driver, DRV_WAITS));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, keyserve_kit_settle(TURNS));
    CHECK(test, !port.calm(driver, DRV_WAITS) && !port.rests(driver));
    CHECK_EQ_U64(test, keyserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
}

static void keyserve_over_an_answered_connection_ends_in_order(ctest_t *test) {
    const keyserve *driver = &keyserve_kit_driver;
    drv_open left;
    CHECK(test, keyserve_kit_start());
    waits = ask_for_no_page();
    CHECK(test, waits_answered());
    left = keyserve_still_open(driver);
    CHECK(test, left.answered != 0);
    CHECK_EQ_U64(test, left.fresh, 0);
    CHECK(test, may_change());
    CHECK(test, the_next_takes(left));
    CHECK(test, !waits->closed);
    waits->gone = true;
    CHECK(test, keyserve_kit_settle(TURNS));
    CHECK(test, waits->closed);
}

static void keyserve_over_half_a_request_is_closed_when_nobody_waits_for_it(ctest_t *test) {
    drv port = keyserve_driver(&keyserve_kit_driver);
    CHECK(test, keyserve_kit_start() && one_waits_silent());
    port.let_go(port.self, DRV_WAITS_FOR_NO_ANSWER);
    CHECK(test, !fresh->closed);
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, keyserve_kit_settle(TURNS));
    port.let_go(port.self, DRV_WAITS);
    CHECK(test, !fresh->closed && port.calm(port.self, DRV_WAITS_FOR_NO_REQUEST));
    port.let_go(port.self, DRV_WAITS_FOR_NO_REQUEST);
    CHECK(test, fresh->closed && may_change());
}

CTEST_SUITE("keyserve_over", {"a_silent_connection_goes_on_with_the_next", keyserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_closed_when_nobody_waits_for_it", keyserve_over_half_a_request_is_closed_when_nobody_waits_for_it},
            {"half_a_request_is_waited_for", keyserve_over_half_a_request_is_waited_for},
            {"an_answered_connection_ends_in_order", keyserve_over_an_answered_connection_ends_in_order})
