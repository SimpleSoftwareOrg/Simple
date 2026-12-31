#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

enum { TURNS = 8, YOUNG_MS = 300, OLD_MS = 11000 };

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

static bool holds_open(const hookserve *driver) {
    drv port = hookserve_driver(&fixture_driver);
    return !port.calm(driver) && !port.rests(driver) && hookserve_still_open(driver).fresh == 0;
}

static uint64_t hooks_now(void) {
    const ports_clock_t *clock = &fixture_driver.config.mono;
    return clock->ops->now_ms(clock->ctx);
}

static void let_go_after(uint64_t wait_ms) {
    drv port = hookserve_driver(&fixture_driver);
    simclock_advance(&fixture_clock, wait_ms);
    port.let_go(port.self, hooks_now());
}

static bool let_go_closes(void) {
    drv port = hookserve_driver(&fixture_driver);
    turn_shut();
    if (fresh->closed || port.let_go == NULL) return false;
    let_go_after(OLD_MS);
    return fresh->closed && may_change();
}

static void hookserve_over_half_a_request_is_waited_for(ctest_t *test) {
    CHECK(test, hookserve_test_start() && one_waits_silent());
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, hookserve_test_settle(TURNS) && holds_open(&fixture_driver));
    CHECK(test, let_go_closes());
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

static bool half_body_ready(void) {
    hooks_bytes_t body = {HOOK_BODY, sizeof HOOK_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    if (!hookserve_test_start()) return false;
    fresh = hookserve_test_post("/hooks/page", body, secret);
    if (fresh == NULL || fresh->more_len <= 2u) return false;
    fresh->more_len = 2u;
    return hookserve_test_settle(TURNS) && fixture_driver.slots[0].phase == HOOKSERVE_PHASE_BODY;
}

static void hookserve_over_half_a_body_is_waited_for(ctest_t *test) {
    CHECK(test, half_body_ready() && holds_open(&fixture_driver));
    CHECK(test, let_go_closes() && fixture_book.hooks == 0);
}

static bool slow_answer_ready(void) {
    hooks_bytes_t body = {HOOK_BODY, sizeof HOOK_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    if (!hookserve_test_start()) return false;
    fresh = hookserve_test_post("/hooks/page", body, secret);
    if (fresh == NULL) return false;
    fresh->window = 1;
    return hookserve_test_settle(TURNS) && fixture_driver.slots[0].phase == HOOKSERVE_PHASE_SENDING && fixture_driver.slots[0].blocked;
}

static void hookserve_over_a_slow_answer_holds_the_exchange(ctest_t *test) {
    CHECK(test, slow_answer_ready() && holds_open(&fixture_driver) && fixture_book.hooks == 1);
    CHECK(test, let_go_closes() && fixture_book.hooks == 1);
}

static bool two_fresh_taken_over(fixture_client_t **other) {
    drv_open left;
    if (!hookserve_test_start()) return false;
    fresh = hookserve_test_connect(HALF, 0);
    *other = hookserve_test_connect(HALF, 0);
    if (fresh == NULL || *other == NULL || !hookserve_test_settle(TURNS)) return false;
    left = hookserve_still_open(&fixture_driver);
    return left.fresh == 3u && may_change() && the_next_takes(left);
}

static bool two_answers_match(const fixture_client_t *other) {
    if (hookserve_test_status(fresh) != 200 || !hookserve_test_says(fresh, "abc") || hookserve_test_says(fresh, "beta")) return false;
    return hookserve_test_status(other) == 200 && hookserve_test_says(other, "beta") && !hookserve_test_says(other, "abc");
}

static void hookserve_over_two_fresh_connections_keep_their_own_answers(ctest_t *test) {
    fixture_client_t *other = NULL;
    CHECK(test, two_fresh_taken_over(&other));
    CHECK(test, feed_get(fresh, HANDSHAKE) && feed_get(other, INSTAGRAM_HANDSHAKE) && hookserve_test_settle(TURNS));
    CHECK(test, two_answers_match(other));
}

static unsigned char hook_raw[FIXTURE_HEAD_BYTES];
static size_t hook_raw_len;

static bool young_half_ready(size_t *half_len) {
    fixture_client_t *built;
    if (!hookserve_test_start()) return false;
    built = hookserve_test_get(HANDSHAKE);
    if (built == NULL || built->given_len <= 10u || built->given_len > sizeof hook_raw) return false;
    memcpy(hook_raw, built->given, built->given_len);
    hook_raw_len = built->given_len;
    *half_len = hook_raw_len / 2u;
    built->given_len = *half_len;
    fresh = built;
    return hookserve_test_settle(TURNS) && !fresh->closed;
}

static void hookserve_over_a_young_half_request_finishes(ctest_t *test) {
    size_t half_len = 0;
    CHECK(test, young_half_ready(&half_len));
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    memcpy(fresh->given, hook_raw, hook_raw_len);
    fresh->given_len = hook_raw_len;
    CHECK(test, hookserve_test_settle(TURNS) && hookserve_test_status(fresh) == 200);
}

static void hookserve_over_an_old_half_request_is_closed(ctest_t *test) {
    size_t half_len = 0;
    CHECK(test, young_half_ready(&half_len));
    turn_shut();
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

static void hookserve_over_a_young_blocked_answer_finishes(ctest_t *test) {
    CHECK(test, slow_answer_ready());
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    fresh->window = FIXTURE_OUT_BYTES;
    CHECK(test, hookserve_test_settle(TURNS) && hookserve_test_status(fresh) == 200 && may_change());
}

static void hookserve_over_an_old_blocked_answer_is_closed(ctest_t *test) {
    CHECK(test, slow_answer_ready());
    turn_shut();
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

CTEST_SUITE("hookserve_over", {"a_silent_connection_goes_on_with_the_next", hookserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_waited_for", hookserve_over_half_a_request_is_waited_for},
            {"half_a_body_is_waited_for", hookserve_over_half_a_body_is_waited_for},
            {"a_slow_answer_holds_the_exchange", hookserve_over_a_slow_answer_holds_the_exchange},
            {"two_fresh_connections_keep_their_own_answers", hookserve_over_two_fresh_connections_keep_their_own_answers},
            {"a_young_half_request_finishes", hookserve_over_a_young_half_request_finishes},
            {"an_old_half_request_is_closed", hookserve_over_an_old_half_request_is_closed},
            {"a_young_blocked_answer_finishes", hookserve_over_a_young_blocked_answer_finishes},
            {"an_old_blocked_answer_is_closed", hookserve_over_an_old_blocked_answer_is_closed})
