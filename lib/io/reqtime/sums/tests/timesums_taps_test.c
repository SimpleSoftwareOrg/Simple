#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/sums/timesums.h"

enum { DAY = 20833, SECOND_US = 1000000, SOON_US = 60000000 };

static const int64_t DAY_US = INT64_C(86400000000);
static const int64_t BEGIN_US = INT64_C(1799971200000000);
static const timetap GONE = {.kind = TIMETAP_GO, .ended = TIMETAP_DRAWN, .sent_ms = {10, 0}, .answered_ms = {210, 0}, .drawn_ms = 250};

static timesums sums;

static const timesums_taps *taps_of(int64_t day) {
    static const timesums_taps none;
    const timesums_day *held = timesums_day_of(&sums, day);
    return held == NULL ? &none : &held->taps;
}

static void answered_by(timerow_kind kind, int64_t after_us, uint32_t whole_us, uint32_t reader_us) {
    timerow row = {.kind = kind & UINT8_MAX, .ended = TIMEROW_WHOLE, .began_us = BEGIN_US + after_us, .whole_us = whole_us, .reader_us = reader_us};
    timesums_add(&sums, &row);
}

static void answered(int64_t after_us, uint32_t whole_us) { answered_by(TIMEROW_PAGE, after_us, whole_us, 0); }

static void told(timetap tap, int64_t after_us, int64_t first, int64_t second) {
    tap.told_us = BEGIN_US + after_us;
    tap.numbers[0] = first == 0 ? 0 : BEGIN_US + first;
    tap.numbers[1] = second == 0 ? 0 : BEGIN_US + second;
    timesums_tap(&sums, &tap);
}

static void ended(timetap_end end, uint32_t drawn_ms) {
    timetap tap = GONE;
    tap.ended = end & UINT8_MAX;
    tap.drawn_ms = drawn_ms;
    told(tap, SOON_US, 1, 0);
}

static void t_the_part_of_the_server_is_without_the_reader(ctest_t *test) {
    timetap press = {.kind = TIMETAP_PRESS, .ended = TIMETAP_DRAWN, .sent_ms = {5, 760}, .answered_ms = {755, 1110}, .drawn_ms = 1150};
    memset(&sums, 0, sizeof sums);
    answered_by(TIMEROW_PRESS, 1, 710000, 10000);
    answered_by(TIMEROW_PAGE, 2, 300000, 0);
    told(press, SOON_US, 1, 2);
    CHECK(test, taps_of(DAY)->count == 1 && taps_of(DAY)->unknown == 0 && taps_of(DAY)->slow == 1);
    CHECK_EQ_U64(test, taps_of(DAY)->known_us, 1150000);
    CHECK_EQ_U64(test, taps_of(DAY)->server_us, 1000000);
}

static void t_a_tap_without_a_request_waited_for_no_server(ctest_t *test) {
    const timetap back = {.kind = TIMETAP_BACK, .ended = TIMETAP_DRAWN, .drawn_ms = 40};
    memset(&sums, 0, sizeof sums);
    told(back, SOON_US, 0, 0);
    CHECK(test, taps_of(DAY)->unknown == 0 && taps_of(DAY)->known_us == 40000 && taps_of(DAY)->server_us == 0);
}

static void t_a_part_that_is_not_known_is_never_nothing(ctest_t *test) {
    timetap turned = GONE;
    turned.sent_ms[0] = 220;
    memset(&sums, 0, sizeof sums);
    told(GONE, SOON_US, 1, 0);
    CHECK(test, taps_of(DAY)->count == 1 && taps_of(DAY)->unknown == 1 && taps_of(DAY)->known_us == 0);
    answered(1, 100000);
    answered(2, 200001);
    answered_by(TIMEROW_CALL, 3, 100000, 0);
    told(GONE, SOON_US, 0, 0);
    told(GONE, SOON_US, 2, 0);
    told(GONE, SOON_US, 3, 0);
    told(turned, SOON_US, 1, 0);
    turned.drawn_ms = UINT32_MAX;
    told(turned, SOON_US, 1, 0);
    turned = GONE;
    turned.drawn_ms = 199;
    told(turned, SOON_US, 1, 0);
    CHECK(test, taps_of(DAY)->count == 7 && taps_of(DAY)->unknown == 7 && taps_of(DAY)->server_us == 0);
    told(GONE, SOON_US, 1, 0);
    CHECK(test, taps_of(DAY)->unknown == 7 && taps_of(DAY)->known_us == 250000 && taps_of(DAY)->server_us == 100000);
}

static void t_a_request_without_an_answer_is_not_known(ctest_t *test) {
    const timetap none = {.kind = TIMETAP_GO, .ended = TIMETAP_DRAWN, .drawn_ms = 9000};
    timetap tap = none;
    memset(&sums, 0, sizeof sums);
    answered(1, 0);
    tap.sent_ms[0] = 5;
    told(tap, SOON_US, 0, 0);
    told(tap, SOON_US, 1, 0);
    told(none, SOON_US, 1, 0);
    tap = GONE;
    tap.sent_ms[1] = 220;
    told(tap, SOON_US, 1, 0);
    CHECK(test, taps_of(DAY)->count == 4 && taps_of(DAY)->unknown == 4 && taps_of(DAY)->known_us == 0);
    CHECK_EQ_U64(test, taps_of(DAY)->slow, 3);
}

static void t_a_picture_without_a_time_is_in_no_class(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    answered(1, 1000);
    ended(TIMETAP_DRAWN, 0);
    CHECK_EQ_U64(test, timesums_taps_most(taps_of(DAY), 50), 0);
    ended(TIMETAP_DRAWN, 300);
    CHECK(test, taps_of(DAY)->count == 2 && taps_of(DAY)->unknown == 1 && taps_of(DAY)->classes[0] == 0);
    CHECK_EQ_U64(test, timesums_taps_most(taps_of(DAY), 50), 300000);
}

static void t_a_number_is_held_for_a_thousand_requests(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    for (uint32_t index = 0; index < TIMESUMS_ANSWERS; index++) answered(index + 1u, 1000);
    told(GONE, SOON_US, 1, 0);
    CHECK_EQ_U64(test, taps_of(DAY)->unknown, 0);
    answered(TIMESUMS_ANSWERS + 1, 1000);
    told(GONE, SOON_US, 1, 0);
    CHECK_EQ_U64(test, taps_of(DAY)->unknown, 1);
    told(GONE, SOON_US, TIMESUMS_ANSWERS + 1, 0);
    CHECK_EQ_U64(test, taps_of(DAY)->unknown, 1);
}

static void t_each_day_has_its_own_numbers(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    answered(DAY_US - 1, 1000);
    told(GONE, DAY_US + 1, DAY_US - 1, 0);
    CHECK(test, taps_of(DAY)->count == 0 && taps_of(DAY + 1)->count == 1 && taps_of(DAY + 1)->unknown == 1);
    told(GONE, DAY_US - 1, DAY_US - 1, 0);
    CHECK(test, taps_of(DAY)->count == 1 && taps_of(DAY)->unknown == 0);
    told(GONE, 0, 0, 0);
    answered(2 * DAY_US, 1000);
    told(GONE, DAY_US - 1, DAY_US - 1, 0);
    CHECK(test, taps_of(DAY)->count == 3 && taps_of(DAY)->unknown == 2);
}

static void t_who_did_not_see_it_waited_at_least_so_long(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    answered(1, 100000);
    ended(TIMETAP_FAILED, 300);
    ended(TIMETAP_LEFT, 1001);
    ended(TIMETAP_HIDDEN, 1000);
    CHECK(test, taps_of(DAY)->count == 3 && taps_of(DAY)->failed == 1 && taps_of(DAY)->left == 2 && taps_of(DAY)->slow == 1);
    CHECK(test, taps_of(DAY)->unknown == 0 && taps_of(DAY)->known_us == 0 && taps_of(DAY)->worst_us == 0);
    CHECK_EQ_U64(test, timesums_taps_most(taps_of(DAY), 50), 0);
}

static void t_usual_and_slow_mean_the_same_as_for_requests(ctest_t *test) {
    const timesums_day *day;
    memset(&sums, 0, sizeof sums);
    for (uint32_t index = 0; index < 100; index++) {
        answered(index + 1u, index < 95 ? 300000 : 7 * SECOND_US);
        ended(TIMETAP_DRAWN, index < 95 ? 300 : 7000);
    }
    ended(TIMETAP_LEFT, 9000);
    day = timesums_day_of(&sums, DAY);
    CHECK(test, day != NULL);
    if (day == NULL) return;
    CHECK(test, memcmp(day->classes[0], day->taps.classes, sizeof day->taps.classes) == 0);
    CHECK_EQ_U64(test, timesums_taps_most(&day->taps, 50), timesums_most(day, 0, 50));
    CHECK_EQ_U64(test, timesums_taps_most(&day->taps, 95), timesums_most(day, 0, 95));
    CHECK_EQ_U64(test, timesums_taps_most(&day->taps, 96), 7 * SECOND_US);
    CHECK_EQ_U64(test, day->taps.slow, 6);
}

static void t_a_length_without_end_is_the_longest(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    ended(TIMETAP_DRAWN, UINT32_MAX);
    CHECK(test, taps_of(DAY)->worst_us == UINT32_MAX && taps_of(DAY)->classes[TIMESUMS_CLASSES - 1] == 1);
}

CTEST_SUITE("timesums_taps", {"the_part_of_the_server_is_without_the_reader", t_the_part_of_the_server_is_without_the_reader},
            {"a_tap_without_a_request_waited_for_no_server", t_a_tap_without_a_request_waited_for_no_server},
            {"a_part_that_is_not_known_is_never_nothing", t_a_part_that_is_not_known_is_never_nothing},
            {"a_request_without_an_answer_is_not_known", t_a_request_without_an_answer_is_not_known},
            {"a_picture_without_a_time_is_in_no_class", t_a_picture_without_a_time_is_in_no_class},
            {"a_number_is_held_for_a_thousand_requests", t_a_number_is_held_for_a_thousand_requests},
            {"each_day_has_its_own_numbers", t_each_day_has_its_own_numbers},
            {"who_did_not_see_it_waited_at_least_so_long", t_who_did_not_see_it_waited_at_least_so_long},
            {"usual_and_slow_mean_the_same_as_for_requests", t_usual_and_slow_mean_the_same_as_for_requests},
            {"a_length_without_end_is_the_longest", t_a_length_without_end_is_the_longest})
