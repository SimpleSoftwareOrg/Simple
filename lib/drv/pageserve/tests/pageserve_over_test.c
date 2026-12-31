#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { TURNS = 8, YOUNG_MS = 300, OLD_MS = 11000 };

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
    return port.rests(port.self) && port.calm(port.self);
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

static uint64_t pages_now(void) {
    const ports_clock_t *clock = &pageserve_kit_driver.config.mono;
    return clock->ops->now_ms(clock->ctx);
}

static void let_go_after(uint64_t wait_ms) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    pageserve_kit_wait(wait_ms);
    port.let_go(port.self, pages_now());
}

static void pageserve_over_half_a_request_is_waited_for_until_it_is_let_go(ctest_t *test) {
    const pageserve *driver = &pageserve_kit_driver;
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, pageserve_kit_start() && one_waits_silent());
    CHECK(test, port.calm(driver));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, pages_settle());
    CHECK(test, !port.calm(driver) && !port.rests(driver));
    CHECK_EQ_U64(test, pageserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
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

static uint32_t over_press_begins;
static uint32_t over_press_steps;
static uint32_t over_press_needed;
static char over_raw[PAGESERVE_KIT_GIVEN];
static const char OVER_PRESS_BODY[] = "{\"yes\":\"00112233445566778899aabbccddeeff\"}";
static const char OVER_PRESS_ANSWER[] = "{\"outcome\":\"done\"}";

static bool over_press_begin(void *context, const pageserve_press *press) {
    (void)context;
    (void)press;
    over_press_begins++;
    return true;
}

static pageserve_step over_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    (void)context;
    answer->handle = *handle;
    over_press_steps++;
    if (over_press_steps < over_press_needed) return PAGESERVE_MORE;
    core_buf_put_str(answer->text, core_str_from_cstr(OVER_PRESS_ANSWER));
    return PAGESERVE_DONE;
}

static void over_press_drop(void *context, const pageserve_press_handle *handle) {
    (void)context;
    (void)handle;
}

static void over_press_enable(uint32_t needed) {
    over_press_begins = 0;
    over_press_steps = 0;
    over_press_needed = needed;
    pageserve_kit_driver.config.presses = (pageserve_presses){.context = &over_press_begins, .begin = over_press_begin,
                                                              .step = over_press_step, .drop = over_press_drop};
}

static size_t over_build_press(void) {
    core_buf_t text;
    if (!core_buf_init(&text, over_raw, sizeof over_raw)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nHost: pages.example.org\r\n"
                                              "Origin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
                                              "Cf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, core_str_from_cstr(pageserve_kit_token("page01")));
    core_buf_put_str(&text, core_str_from_cstr("\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, sizeof OVER_PRESS_BODY - 1u);
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(OVER_PRESS_BODY));
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

static bool feed_get(pageserve_kit_client *client, const char *target) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    size_t len = pageserve_kit_write_ask(&ask, over_raw, sizeof over_raw);
    return len > 0 && pageserve_kit_feed(client, over_raw, len);
}

static bool half_press_ready(void) {
    size_t len;
    if (!pageserve_kit_start()) return false;
    over_press_enable(1);
    len = over_build_press();
    fresh = len > 4u ? pageserve_kit_connect(over_raw, len - 4u) : NULL;
    return fresh != NULL && pages_settle() && pageserve_kit_driver.slots[0].phase == PAGESERVE_PRESS_BODY;
}

static void pageserve_over_half_a_press_body_is_waited_for_until_let_go(ctest_t *test) {
    const pageserve *driver = &pageserve_kit_driver;
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, half_press_ready());
    CHECK(test, !port.calm(driver) && !port.rests(driver));
    turn_shut();
    CHECK(test, !fresh->closed && pageserve_still_open(driver).fresh == 0);
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change() && over_press_begins == 0);
}

static bool slow_answer_ready(void) {
    pageserve_kit_ask ask;
    if (!pageserve_kit_start()) return false;
    ask = pageserve_kit_get("/");
    fresh = pageserve_kit_send(&ask);
    if (fresh == NULL) return false;
    fresh->window = 1;
    return pages_settle() && pageserve_kit_driver.slots[0].phase == PAGESERVE_SENDING && pageserve_kit_driver.slots[0].blocked;
}

static void pageserve_over_a_slow_answer_holds_the_exchange(ctest_t *test) {
    const pageserve *driver = &pageserve_kit_driver;
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, slow_answer_ready());
    CHECK(test, !port.calm(driver) && !port.rests(driver) && pageserve_still_open(driver).fresh == 0);
    turn_shut();
    CHECK(test, !fresh->closed && pageserve_still_open(driver).answered == 0);
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

static bool press_in_work_ready(void) {
    size_t len;
    if (!pageserve_kit_start()) return false;
    over_press_enable(2);
    len = over_build_press();
    fresh = len > 0 ? pageserve_kit_connect(over_raw, len) : NULL;
    if (fresh == NULL) return false;
    pageserve_kit_turns(1);
    return pageserve_kit_driver.slots[0].phase == PAGESERVE_WORKING;
}

static bool press_answered(void) {
    if (!pages_settle() || pageserve_kit_status(fresh) != 200 || !pageserve_kit_body_is(fresh, OVER_PRESS_ANSWER)) return false;
    return over_press_begins == 1 && over_press_steps == 2 && fresh->closed && may_change();
}

static void pageserve_over_a_press_in_work_finishes_first(ctest_t *test) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, press_in_work_ready());
    CHECK(test, port.calm(port.self) && !port.rests(port.self));
    turn_shut();
    CHECK(test, press_answered());
}

static bool mixed_taken_over(pageserve_kit_client **other) {
    drv_open left;
    if (!pageserve_kit_start()) return false;
    waits = ask_for_no_page();
    if (!waits_answered()) return false;
    fresh = pageserve_kit_connect("", 0);
    *other = pageserve_kit_connect("", 0);
    if (fresh == NULL || *other == NULL || !pages_settle()) return false;
    left = pageserve_still_open(&pageserve_kit_driver);
    return left.answered != 0 && left.fresh != 0 && may_change() && the_next_takes(left);
}

static bool mixed_answers_match(const pageserve_kit_client *other) {
    if (pageserve_kit_status(fresh) != 200 || !pageserve_kit_says(fresh, "<title>Club</title>")) return false;
    if (pageserve_kit_says(fresh, "Signed in") || pageserve_kit_status(other) != 200) return false;
    return pageserve_kit_says(other, "<title>Signed in</title>") && !pageserve_kit_says(other, "<title>Club</title>") && !waits->closed;
}

static void pageserve_over_mixed_open_connections_never_mix_answers(ctest_t *test) {
    pageserve_kit_client *other = NULL;
    CHECK(test, mixed_taken_over(&other));
    CHECK(test, feed_get(fresh, "/") && feed_get(other, "/app/in") && pages_settle());
    CHECK(test, mixed_answers_match(other));
    waits->gone = true;
    CHECK(test, pages_settle() && waits->closed && may_change());
}

static bool young_half_ready(size_t *half_len, size_t *full_len) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    size_t len = pageserve_kit_write_ask(&ask, over_raw, sizeof over_raw);
    if (!pageserve_kit_start() || len <= 10u) return false;
    *half_len = len / 2u;
    *full_len = len;
    fresh = pageserve_kit_connect(over_raw, *half_len);
    return fresh != NULL && pages_settle() && !fresh->closed;
}

static void pageserve_over_a_young_half_request_finishes(ctest_t *test) {
    size_t half_len = 0;
    size_t full_len = 0;
    CHECK(test, young_half_ready(&half_len, &full_len));
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    CHECK(test, pageserve_kit_feed(fresh, over_raw + half_len, full_len - half_len) && pages_settle());
    CHECK_EQ_U64(test, pageserve_kit_status(fresh), 200);
}

static void pageserve_over_an_old_half_request_is_closed(ctest_t *test) {
    size_t half_len = 0;
    size_t full_len = 0;
    CHECK(test, young_half_ready(&half_len, &full_len));
    turn_shut();
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

static void pageserve_over_a_young_blocked_answer_finishes(ctest_t *test) {
    CHECK(test, slow_answer_ready());
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    fresh->window = PAGESERVE_KIT_TAKEN;
    CHECK(test, pages_settle() && pageserve_kit_status(fresh) == 200 && may_change());
}

static void pageserve_over_an_old_blocked_answer_is_closed(ctest_t *test) {
    CHECK(test, slow_answer_ready());
    turn_shut();
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

CTEST_SUITE("pageserve_over", {"a_silent_connection_goes_on_with_the_next", pageserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_waited_for_until_it_is_let_go", pageserve_over_half_a_request_is_waited_for_until_it_is_let_go},
            {"an_answered_connection_ends_in_order", pageserve_over_an_answered_connection_ends_in_order},
            {"half_a_press_body_is_waited_for_until_let_go", pageserve_over_half_a_press_body_is_waited_for_until_let_go},
            {"a_slow_answer_holds_the_exchange", pageserve_over_a_slow_answer_holds_the_exchange},
            {"a_press_in_work_finishes_first", pageserve_over_a_press_in_work_finishes_first},
            {"mixed_open_connections_never_mix_answers", pageserve_over_mixed_open_connections_never_mix_answers},
            {"a_young_half_request_finishes", pageserve_over_a_young_half_request_finishes},
            {"an_old_half_request_is_closed", pageserve_over_an_old_half_request_is_closed},
            {"a_young_blocked_answer_finishes", pageserve_over_a_young_blocked_answer_finishes},
            {"an_old_blocked_answer_is_closed", pageserve_over_an_old_blocked_answer_is_closed})
