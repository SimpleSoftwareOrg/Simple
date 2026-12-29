#include <string.h>

#include "apps/club/clubd/press_ask/press_ask_desk.h"
#include "ctest/ctest.h"

enum { DESK_PERSON = 7, DESK_AT_MS = 1000 };

static press_ask_desk first;
static press_ask_desk second;
static uint64_t desk_now;

static uint64_t desk_now_ms(void *context) {
    (void)context;
    return desk_now;
}

static const ports_clock_ops_t desk_clock_ops = {.now_ms = desk_now_ms};
static const ports_clock_t desk_clock = {.ops = &desk_clock_ops, .ctx = NULL};

static const pageserve_press *desk_press(void) {
    static pageserve_press press;
    press = (pageserve_press){.person = {.number = DESK_PERSON}};
    memset(press.number, 0x5a, sizeof press.number);
    return &press;
}

static bool desk_opens(press_ask_desk *desk) {
    const screenasks_question question = {.person = DESK_PERSON, .action = 1, .part = 1, .parts = 1, .offers_yes = true};
    screenasks_number number;
    memset(number.bytes, 0x5a, sizeof number.bytes);
    return screenasks_open(&desk->book, &question, &number, desk_now) == SCREENASKS_OPENED;
}

static void desk_begin(press_ask_desk *desk) {
    press_ask_desk_clear(desk);
    press_ask_desk_ports(desk, &desk_clock, NULL);
}

static void t_a_question_stays_on_the_desk_that_opened_it(ctest_t *test) {
    press_ask_yes_out out;
    desk_now = DESK_AT_MS;
    desk_begin(&first);
    desk_begin(&second);
    CHECK(test, desk_opens(&first));
    desk_now += SCREENASKS_WAIT_MS;
    CHECK_EQ_U64(test, press_ask_desk_yes(&second, desk_press(), &out), SCREENASKS_GONE);
    CHECK_EQ_U64(test, press_ask_desk_no(&second, desk_press()), SCREENASKS_GONE);
    CHECK_EQ_U64(test, press_ask_desk_yes(&first, desk_press(), &out), SCREENASKS_DONE);
    CHECK_EQ_U64(test, out.held.person, DESK_PERSON);
}

static void t_a_desk_that_was_cleared_holds_no_question_and_no_clock(ctest_t *test) {
    desk_now = DESK_AT_MS;
    desk_begin(&first);
    CHECK(test, desk_opens(&first));
    press_ask_desk_clear(&first);
    CHECK_EQ_U64(test, press_ask_desk_no(&first, desk_press()), SCREENASKS_GONE);
    press_ask_desk_ports(&first, &desk_clock, NULL);
    CHECK_EQ_U64(test, press_ask_desk_no(&first, desk_press()), SCREENASKS_GONE);
}

static void t_the_desk_of_the_old_calls_is_another_one(ctest_t *test) {
    desk_now = DESK_AT_MS;
    desk_begin(&first);
    press_ask_reset();
    press_ask_ports(&desk_clock, NULL);
    CHECK(test, desk_opens(&first));
    CHECK_EQ_U64(test, press_ask_no(desk_press()), SCREENASKS_GONE);
    CHECK_EQ_U64(test, press_ask_desk_no(&first, desk_press()), SCREENASKS_DONE);
}

CTEST_SUITE("press_ask_desk",
            {"a_question_stays_on_the_desk_that_opened_it", t_a_question_stays_on_the_desk_that_opened_it},
            {"a_desk_that_was_cleared_holds_no_question_and_no_clock", t_a_desk_that_was_cleared_holds_no_question_and_no_clock},
            {"the_desk_of_the_old_calls_is_another_one", t_the_desk_of_the_old_calls_is_another_one})
