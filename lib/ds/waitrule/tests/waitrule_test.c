#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/waitrule/waitrule.h"

enum { WARM_TIMES = 9, MARGIN = 30, SHORT = 300, HOUR = 3600, HALF_HOUR = 1800, SHORT_HOLD = 270, LONG_HOLD = 540, CALLS = 20 };

static waitrule_wait wait_of(uint32_t warm_s) { return (waitrule_wait){.warm_s = warm_s, .can_go_on = true}; }

static waitrule_wait held_for(uint32_t warm_s, uint32_t held_s) {
    return (waitrule_wait){.warm_s = warm_s, .held_s = held_s, .can_go_on = true};
}

static waitrule_wait lasting(uint32_t expected_s, uint32_t waited_s, uint32_t held_s) {
    return (waitrule_wait){.warm_s = SHORT, .held_s = held_s, .waited_s = waited_s, .expected_s = expected_s, .can_go_on = true};
}

static void check_rule(ctest_t *test, waitrule_rule rule, waitrule_wait wait, waitrule_answer expected) {
    waitrule_answer answer = waitrule_ask(&rule, &wait);
    CHECK_EQ_U64(test, answer.verdict, expected.verdict);
    CHECK_EQ_U64(test, answer.hold_s, expected.hold_s);
}

static void check(ctest_t *test, waitrule_wait wait, waitrule_verdict verdict, uint32_t hold_s) {
    check_rule(test, waitrule_usual(), wait, (waitrule_answer){.verdict = verdict, .hold_s = hold_s});
}

static void t_a_call_returns_before_the_context_goes_cold(ctest_t *test) {
    static const uint32_t warm[WARM_TIMES] = {60, 61, SHORT, 301, 569, 570, 571, HOUR, UINT32_MAX};
    static const uint32_t hold[WARM_TIMES] = {30, 31, SHORT_HOLD, 271, 539, LONG_HOLD, LONG_HOLD, LONG_HOLD, LONG_HOLD};
    waitrule_rule rule = waitrule_usual();
    for (uint32_t index = 0; index < WARM_TIMES; index++) {
        waitrule_wait wait = wait_of(warm[index]);
        check(test, wait, WAITRULE_HOLD, hold[index]);
        CHECK(test, waitrule_ask(&rule, &wait).hold_s <= warm[index] - MARGIN);
    }
    check(test, wait_of(0), WAITRULE_HOLD, SHORT_HOLD);
}

static void t_a_warm_time_under_a_minute_counts_as_unknown(ctest_t *test) {
    check(test, wait_of(1), WAITRULE_HOLD, SHORT_HOLD);
    check(test, wait_of(59), WAITRULE_HOLD, SHORT_HOLD);
    check(test, wait_of(60), WAITRULE_HOLD, 30);
}

static void t_the_hold_counts_from_the_start_of_the_call(ctest_t *test) {
    check(test, held_for(SHORT, 1), WAITRULE_HOLD, SHORT_HOLD - 1);
    check(test, held_for(SHORT, SHORT_HOLD - 1), WAITRULE_HOLD, 1);
    check(test, held_for(SHORT, SHORT_HOLD), WAITRULE_STILL, 0);
    check(test, held_for(SHORT, SHORT_HOLD + 1), WAITRULE_STILL, 0);
    check(test, held_for(SHORT, UINT32_MAX), WAITRULE_STILL, 0);
    check(test, held_for(60, MARGIN - 1), WAITRULE_HOLD, 1);
    check(test, held_for(60, MARGIN), WAITRULE_STILL, 0);
    check(test, held_for(HOUR, LONG_HOLD - 1), WAITRULE_HOLD, 1);
    check(test, held_for(HOUR, LONG_HOLD), WAITRULE_STILL, 0);
}

static void t_a_long_wait_rests(ctest_t *test) {
    waitrule_wait warm_for_an_hour = lasting(HALF_HOUR + 1, 0, 0);
    warm_for_an_hour.warm_s = HOUR;
    check(test, lasting(HALF_HOUR + 1, 0, 0), WAITRULE_REST, 0);
    check(test, warm_for_an_hour, WAITRULE_REST, 0);
    check(test, lasting(HALF_HOUR, 0, 0), WAITRULE_HOLD, SHORT_HOLD);
    check(test, lasting(5000, 5000 - HALF_HOUR - 1, 0), WAITRULE_REST, 0);
    check(test, lasting(5000, 5000 - HALF_HOUR, 0), WAITRULE_HOLD, SHORT_HOLD);
    check(test, lasting(UINT32_MAX, 0, 0), WAITRULE_REST, 0);
    check(test, lasting(UINT32_MAX, SHORT_HOLD, SHORT_HOLD), WAITRULE_REST, 0);
}

static void t_a_wait_over_its_time_counts_as_unknown(ctest_t *test) {
    check(test, lasting(5000, 6000, 0), WAITRULE_HOLD, SHORT_HOLD);
    check(test, lasting(5000, 6000, SHORT_HOLD), WAITRULE_STILL, 0);
    check(test, lasting(5000, UINT32_MAX, 0), WAITRULE_HOLD, SHORT_HOLD);
}

static void t_a_wait_that_cannot_go_on_never_rests(ctest_t *test) {
    waitrule_wait wait = lasting(UINT32_MAX, 0, 0);
    wait.can_go_on = false;
    check(test, wait, WAITRULE_HOLD, SHORT_HOLD);
    wait.held_s = SHORT_HOLD;
    check(test, wait, WAITRULE_STILL, 0);
    wait.expected_s = 0;
    wait.stills = 3;
    check(test, wait, WAITRULE_STILL, 0);
    wait.stills = UINT32_MAX;
    check(test, wait, WAITRULE_STILL, 0);
}

static void play_call(ctest_t *test, waitrule_wait *wait, uint32_t hold_s, waitrule_verdict end) {
    wait->held_s = 0;
    check(test, *wait, WAITRULE_HOLD, hold_s);
    wait->held_s = hold_s;
    wait->waited_s += hold_s;
    check(test, *wait, end, 0);
    wait->stills += 1;
}

static void t_an_unknown_length_rests_after_the_fourth_call(ctest_t *test) {
    static const uint32_t warm[] = {SHORT, 0, 1, 59};
    for (uint32_t index = 0; index < sizeof warm / sizeof warm[0]; index++) {
        waitrule_wait wait = wait_of(warm[index]);
        play_call(test, &wait, SHORT_HOLD, WAITRULE_STILL);
        play_call(test, &wait, SHORT_HOLD, WAITRULE_STILL);
        play_call(test, &wait, SHORT_HOLD, WAITRULE_STILL);
        play_call(test, &wait, SHORT_HOLD, WAITRULE_REST);
        CHECK_EQ_U64(test, wait.waited_s, 1080);
    }
}

static void t_only_a_warm_time_of_five_minutes_or_less_rests_by_counting(ctest_t *test) {
    waitrule_wait wait = held_for(SHORT + 1, SHORT);
    waitrule_wait shorter = held_for(60, MARGIN);
    wait.stills = UINT32_MAX;
    shorter.stills = 3;
    check(test, wait, WAITRULE_STILL, 0);
    check(test, shorter, WAITRULE_REST, 0);
}

static void t_an_hour_of_warmth_does_not_rest_by_counting(ctest_t *test) {
    waitrule_wait wait = wait_of(HOUR);
    for (uint32_t call = 0; call < CALLS; call++) play_call(test, &wait, LONG_HOLD, WAITRULE_STILL);
    CHECK_EQ_U64(test, wait.waited_s, CALLS * LONG_HOLD);
}

static void t_the_fourth_call_is_held_before_it_rests(ctest_t *test) {
    waitrule_wait wait = wait_of(SHORT);
    wait.stills = 3;
    check(test, wait, WAITRULE_HOLD, SHORT_HOLD);
    wait.held_s = SHORT_HOLD - 1;
    check(test, wait, WAITRULE_HOLD, 1);
    wait.held_s = SHORT_HOLD;
    check(test, wait, WAITRULE_REST, 0);
    wait.stills = 2;
    check(test, wait, WAITRULE_STILL, 0);
}

static void t_the_numbers_are_configuration(ctest_t *test) {
    waitrule_rule rule = {.margin_s = 10, .hold_most_s = 100, .usual_warm_s = 60, .rest_after_s = 500, .stills_most = 1};
    waitrule_wait counted = held_for(60, 50);
    counted.stills = 1;
    check_rule(test, rule, wait_of(0), (waitrule_answer){WAITRULE_HOLD, 50});
    check_rule(test, rule, wait_of(19), (waitrule_answer){WAITRULE_HOLD, 50});
    check_rule(test, rule, wait_of(20), (waitrule_answer){WAITRULE_HOLD, 10});
    check_rule(test, rule, wait_of(200), (waitrule_answer){WAITRULE_HOLD, 100});
    check_rule(test, rule, counted, (waitrule_answer){WAITRULE_REST, 0});
    check_rule(test, rule, lasting(501, 0, 0), (waitrule_answer){WAITRULE_REST, 0});
    check_rule(test, rule, lasting(500, 0, 0), (waitrule_answer){WAITRULE_HOLD, 100});
}

static void t_odd_numbers_still_hold_for_a_second(ctest_t *test) {
    waitrule_rule zeros = {0};
    waitrule_rule no_margin = {.hold_most_s = 100, .usual_warm_s = 60};
    waitrule_rule wide_margin = {.margin_s = UINT32_MAX / 2 + 1, .hold_most_s = 100, .usual_warm_s = 60};
    check_rule(test, zeros, wait_of(0), (waitrule_answer){WAITRULE_HOLD, 1});
    check_rule(test, zeros, wait_of(HOUR), (waitrule_answer){WAITRULE_HOLD, 1});
    check_rule(test, zeros, held_for(0, 1), (waitrule_answer){WAITRULE_REST, 0});
    check_rule(test, no_margin, wait_of(0), (waitrule_answer){WAITRULE_HOLD, 60});
    check_rule(test, no_margin, wait_of(1), (waitrule_answer){WAITRULE_HOLD, 1});
    check_rule(test, wide_margin, wait_of(HOUR), (waitrule_answer){WAITRULE_HOLD, 1});
    check_rule(test, wide_margin, wait_of(UINT32_MAX), (waitrule_answer){WAITRULE_HOLD, 1});
}

static void t_the_usual_numbers(ctest_t *test) {
    waitrule_rule rule = waitrule_usual();
    CHECK_EQ_U64(test, rule.margin_s, 30);
    CHECK_EQ_U64(test, rule.hold_most_s, 540);
    CHECK_EQ_U64(test, rule.usual_warm_s, 300);
    CHECK_EQ_U64(test, rule.rest_after_s, 1800);
    CHECK_EQ_U64(test, rule.stills_most, 3);
}

CTEST_SUITE("waitrule",
            {"a_call_returns_before_the_context_goes_cold", t_a_call_returns_before_the_context_goes_cold},
            {"a_warm_time_under_a_minute_counts_as_unknown", t_a_warm_time_under_a_minute_counts_as_unknown},
            {"the_hold_counts_from_the_start_of_the_call", t_the_hold_counts_from_the_start_of_the_call},
            {"a_long_wait_rests", t_a_long_wait_rests},
            {"a_wait_over_its_time_counts_as_unknown", t_a_wait_over_its_time_counts_as_unknown},
            {"a_wait_that_cannot_go_on_never_rests", t_a_wait_that_cannot_go_on_never_rests},
            {"an_unknown_length_rests_after_the_fourth_call", t_an_unknown_length_rests_after_the_fourth_call},
            {"only_a_warm_time_of_five_minutes_or_less_rests_by_counting", t_only_a_warm_time_of_five_minutes_or_less_rests_by_counting},
            {"an_hour_of_warmth_does_not_rest_by_counting", t_an_hour_of_warmth_does_not_rest_by_counting},
            {"the_fourth_call_is_held_before_it_rests", t_the_fourth_call_is_held_before_it_rests},
            {"the_numbers_are_configuration", t_the_numbers_are_configuration},
            {"odd_numbers_still_hold_for_a_second", t_odd_numbers_still_hold_for_a_second},
            {"the_usual_numbers", t_the_usual_numbers})
