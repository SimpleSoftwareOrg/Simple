#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

enum { TURNS = 8, YOUNG_MS = 300, OLD_MS = 11000 };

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
    return port.rests(port.self) && port.calm(port.self);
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

static uint64_t keys_now(void) {
    const ports_clock_t *clock = &keyserve_kit_driver.config.mono;
    return clock->ops->now_ms(clock->ctx);
}

static void let_go_after(uint64_t wait_ms) {
    drv port = keyserve_driver(&keyserve_kit_driver);
    keyserve_kit_wait(wait_ms);
    port.let_go(port.self, keys_now());
}

static void keyserve_over_half_a_request_is_waited_for_until_it_is_let_go(ctest_t *test) {
    const keyserve *driver = &keyserve_kit_driver;
    drv port = keyserve_driver(&keyserve_kit_driver);
    CHECK(test, keyserve_kit_start() && one_waits_silent());
    CHECK(test, port.calm(driver));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, keyserve_kit_settle(TURNS));
    CHECK(test, !port.calm(driver) && !port.rests(driver));
    CHECK_EQ_U64(test, keyserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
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

static char over_raw[KEYSERVE_KIT_GIVEN];

static bool feed_get(keyserve_kit_client *client, const char *target) {
    keyserve_kit_ask ask = keyserve_kit_get(target);
    size_t len = keyserve_kit_write_ask(&ask, over_raw, sizeof over_raw);
    return len > 0 && keyserve_kit_feed(client, over_raw, len);
}

static bool half_body_ready(void) {
    keyserve_kit_ask ask;
    size_t len;
    if (!keyserve_kit_start()) return false;
    ask = keyserve_kit_put("/keys/1/0", "alpha-first-value-0123456789");
    len = keyserve_kit_write_ask(&ask, over_raw, sizeof over_raw);
    fresh = len > 4u ? keyserve_kit_connect(over_raw, len - 4u) : NULL;
    return fresh != NULL && keyserve_kit_settle(TURNS) && keyserve_kit_driver.slots[0].phase == KEYSERVE_BODY;
}

static void keyserve_over_half_a_body_is_waited_for_until_let_go(ctest_t *test) {
    const keyserve *driver = &keyserve_kit_driver;
    drv port = keyserve_driver(&keyserve_kit_driver);
    CHECK(test, half_body_ready());
    CHECK(test, !port.calm(driver) && !port.rests(driver));
    turn_shut();
    CHECK(test, !fresh->closed && keyserve_still_open(driver).fresh == 0 && keyserve_kit_change(1) == 0);
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change() && keyserve_kit_change(1) == 0);
}

static bool slow_answer_ready(void) {
    if (!keyserve_kit_start()) return false;
    fresh = ask_for_the_page();
    if (fresh == NULL) return false;
    fresh->window = 1;
    return keyserve_kit_settle(TURNS) && keyserve_kit_driver.slots[0].phase == KEYSERVE_SENDING && keyserve_kit_driver.slots[0].blocked;
}

static void keyserve_over_a_slow_answer_holds_the_exchange(ctest_t *test) {
    const keyserve *driver = &keyserve_kit_driver;
    drv port = keyserve_driver(&keyserve_kit_driver);
    CHECK(test, slow_answer_ready());
    CHECK(test, !port.calm(driver) && !port.rests(driver) && keyserve_still_open(driver).fresh == 0);
    turn_shut();
    CHECK(test, !fresh->closed && keyserve_still_open(driver).answered == 0);
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

static bool mixed_taken_over(keyserve_kit_client **other) {
    drv_open left;
    if (!keyserve_kit_start()) return false;
    waits = ask_for_no_page();
    if (!waits_answered()) return false;
    fresh = keyserve_kit_connect("", 0);
    *other = keyserve_kit_connect("", 0);
    if (fresh == NULL || *other == NULL || !keyserve_kit_settle(TURNS)) return false;
    left = keyserve_still_open(&keyserve_kit_driver);
    return left.answered != 0 && left.fresh != 0 && may_change() && the_next_takes(left);
}

static bool mixed_fed(keyserve_kit_client *other) {
    return feed_get(fresh, "/keys") && feed_get(other, "/keys/unknown") && keyserve_kit_settle(TURNS);
}

static bool mixed_answers_match(const keyserve_kit_client *other) {
    return keyserve_kit_status(fresh) == 200 && keyserve_kit_status(other) == 404 && !waits->closed;
}

static void keyserve_over_mixed_open_connections_never_mix_answers(ctest_t *test) {
    keyserve_kit_client *other = NULL;
    CHECK(test, mixed_taken_over(&other) && mixed_fed(other));
    CHECK(test, mixed_answers_match(other));
    waits->gone = true;
    CHECK(test, keyserve_kit_settle(TURNS) && waits->closed && may_change());
}

static bool young_half_ready(size_t *half_len, size_t *full_len) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys");
    size_t len = keyserve_kit_write_ask(&ask, over_raw, sizeof over_raw);
    if (!keyserve_kit_start() || len <= 10u) return false;
    *half_len = len / 2u;
    *full_len = len;
    fresh = keyserve_kit_connect(over_raw, *half_len);
    return fresh != NULL && keyserve_kit_settle(TURNS) && !fresh->closed;
}

static void keyserve_over_a_young_half_request_finishes(ctest_t *test) {
    size_t half_len = 0;
    size_t full_len = 0;
    CHECK(test, young_half_ready(&half_len, &full_len));
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    CHECK(test, keyserve_kit_feed(fresh, over_raw + half_len, full_len - half_len) && keyserve_kit_settle(TURNS));
    CHECK_EQ_U64(test, keyserve_kit_status(fresh), 200);
}

static void keyserve_over_an_old_half_request_is_closed(ctest_t *test) {
    size_t half_len = 0;
    size_t full_len = 0;
    CHECK(test, young_half_ready(&half_len, &full_len));
    turn_shut();
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

static void keyserve_over_a_young_blocked_answer_finishes(ctest_t *test) {
    CHECK(test, slow_answer_ready());
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    fresh->window = KEYSERVE_KIT_TAKEN;
    CHECK(test, keyserve_kit_settle(TURNS) && keyserve_kit_status(fresh) == 200 && may_change());
}

static void keyserve_over_an_old_blocked_answer_is_closed(ctest_t *test) {
    CHECK(test, slow_answer_ready());
    turn_shut();
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

CTEST_SUITE("keyserve_over", {"a_silent_connection_goes_on_with_the_next", keyserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_waited_for_until_it_is_let_go", keyserve_over_half_a_request_is_waited_for_until_it_is_let_go},
            {"an_answered_connection_ends_in_order", keyserve_over_an_answered_connection_ends_in_order},
            {"half_a_body_is_waited_for_until_let_go", keyserve_over_half_a_body_is_waited_for_until_let_go},
            {"a_slow_answer_holds_the_exchange", keyserve_over_a_slow_answer_holds_the_exchange},
            {"mixed_open_connections_never_mix_answers", keyserve_over_mixed_open_connections_never_mix_answers},
            {"a_young_half_request_finishes", keyserve_over_a_young_half_request_finishes},
            {"an_old_half_request_is_closed", keyserve_over_an_old_half_request_is_closed},
            {"a_young_blocked_answer_finishes", keyserve_over_a_young_blocked_answer_finishes},
            {"an_old_blocked_answer_is_closed", keyserve_over_an_old_blocked_answer_is_closed})
