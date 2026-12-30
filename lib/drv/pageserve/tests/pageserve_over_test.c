#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { TURNS = 8 };

static const unsigned char HALF[] = {'G', 'E', 'T', ' ', '/'};

static pageserve_kit_client *fresh;
static pageserve_kit_client *waits;

static bool pages_settle(void) {
    pageserve_kit_turns(TURNS);
    return true;
}

static pageserve_kit_client *ask_for_no_page(void) {
    pageserve_kit_ask ask = pageserve_kit_get("/app/unknown");
    return pageserve_kit_send(&ask);
}

static void turn_shut(void) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    drv_turn turn = {.starts = evhost_starts(&pageserve_kit_host), .shut = true};
    port.turn(port.self, &turn);
}

static bool one_waits_silent(void) {
    fresh = pageserve_kit_connect("", 0);
    if (fresh == NULL || !pages_settle()) return false;
    return fresh->accepted && !fresh->closed;
}

static bool two_ask_while_shut(void) {
    waits = pageserve_kit_look("/a");
    if (waits == NULL) return false;
    memcpy(fresh->given, waits->given, waits->given_len);
    fresh->given_len = waits->given_len;
    turn_shut();
    return true;
}

static bool may_change(void) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    return port.rests(port.self) && port.calm(port.self, DRV_WAITS);
}

static bool the_next_takes(drv_open left) {
    pageserve_config config = pageserve_kit_driver.config;
    if (!pageserve_init(&pageserve_kit_driver, &config)) return false;
    pageserve_take_over(&pageserve_kit_driver, left);
    return pages_settle();
}

static bool waits_answered(void) {
    return waits != NULL && pages_settle() && waits->out_len > 0 && !waits->closed;
}

static void pageserve_over_a_silent_connection_goes_on_with_the_next(ctest_t *test) {
    const pageserve *driver = &pageserve_kit_driver;
    drv_open left;
    CHECK(test, pageserve_kit_start() && one_waits_silent() && two_ask_while_shut());
    CHECK(test, !waits->accepted);
    CHECK_EQ_U64(test, fresh->taken, 0);
    CHECK(test, may_change());
    left = pageserve_still_open(driver);
    CHECK(test, left.fresh != 0);
    CHECK_EQ_U64(test, left.answered, 0);
    CHECK(test, the_next_takes(left));
    CHECK_EQ_U64(test, pageserve_kit_status(fresh), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(waits), 200);
}

static void pageserve_over_half_a_request_is_waited_for(ctest_t *test) {
    const pageserve *driver = &pageserve_kit_driver;
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, pageserve_kit_start() && one_waits_silent());
    CHECK(test, port.calm(driver, DRV_WAITS));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, pages_settle());
    CHECK(test, !port.calm(driver, DRV_WAITS) && !port.rests(driver));
    CHECK_EQ_U64(test, pageserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
}

static void pageserve_over_an_answered_connection_ends_in_order(ctest_t *test) {
    const pageserve *driver = &pageserve_kit_driver;
    drv_open left;
    CHECK(test, pageserve_kit_start());
    waits = ask_for_no_page();
    CHECK(test, waits_answered());
    left = pageserve_still_open(driver);
    CHECK(test, left.answered != 0);
    CHECK_EQ_U64(test, left.fresh, 0);
    CHECK(test, may_change());
    CHECK(test, the_next_takes(left));
    CHECK(test, !waits->closed);
    waits->gone = true;
    CHECK(test, pages_settle());
    CHECK(test, waits->closed);
}

static void pageserve_over_half_a_request_is_closed_when_nobody_waits_for_it(ctest_t *test) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, pageserve_kit_start() && one_waits_silent());
    port.let_go(port.self, DRV_WAITS_FOR_NO_ANSWER);
    CHECK(test, !fresh->closed);
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, pages_settle());
    port.let_go(port.self, DRV_WAITS);
    CHECK(test, !fresh->closed && port.calm(port.self, DRV_WAITS_FOR_NO_REQUEST));
    port.let_go(port.self, DRV_WAITS_FOR_NO_REQUEST);
    CHECK(test, fresh->closed && may_change());
}

static bool one_reads_slowly(void) {
    waits = pageserve_kit_look("/a");
    if (waits == NULL) return false;
    waits->window = 1;
    return pages_settle() && waits->out_len == 1;
}

static void pageserve_over_a_slow_reader_is_waited_for_longer(ctest_t *test) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, pageserve_kit_start() && one_reads_slowly());
    CHECK(test, !port.calm(port.self, DRV_WAITS_FOR_NO_REQUEST) && port.calm(port.self, DRV_WAITS_FOR_NO_ANSWER));
    port.let_go(port.self, DRV_WAITS_FOR_NO_REQUEST);
    CHECK(test, !waits->closed);
    port.let_go(port.self, DRV_WAITS_FOR_NO_ANSWER);
    CHECK(test, waits->closed && may_change());
}

CTEST_SUITE("pageserve_over", {"a_silent_connection_goes_on_with_the_next", pageserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_closed_when_nobody_waits_for_it", pageserve_over_half_a_request_is_closed_when_nobody_waits_for_it},
            {"a_slow_reader_is_waited_for_longer", pageserve_over_a_slow_reader_is_waited_for_longer},
            {"half_a_request_is_waited_for", pageserve_over_half_a_request_is_waited_for},
            {"an_answered_connection_ends_in_order", pageserve_over_an_answered_connection_ends_in_order})
