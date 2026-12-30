#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

enum { NIGHT = 5, NEXT_NIGHT = 6, FIRST_NUMBER = 20, CROWD = 100, WHOLE_DEFAULTS = 12, PERSON = 7 };

static money_venue_shifts_total total;

static void sum_nights(unsigned first, unsigned after) {
    money_venue_span span = {.from_utc = money_venue_bench_start(first), .to_utc = money_venue_bench_start(after)};
    money_venue_shifts_total_between(money_venue_bench_state(), &span, &total);
}

static bool paid_row(unsigned event, uint8_t slot, uint32_t person, int32_t pay) {
    staff_shift_row row = money_venue_bench_row_fact(event, (money_venue_bench_place){BENCH_DOOR, slot},
                                                     STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED | STAFF_ROW_TIMES_FIXED,
                                                     person);
    row.pay_cents = pay;
    return money_venue_bench_row_fact_fold(&row);
}

static bool event_on(unsigned number, int64_t start) {
    return money_venue_bench_event(number, start, start + BENCH_HOUR);
}

static void t_all_sixteen_shifts_of_an_event_are_summed(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, event_on(FIRST_NUMBER, money_venue_bench_start(NIGHT)));
    for (uint8_t slot = 1; slot <= MONEY_VENUE_PER_EVENT; slot++) {
        CHECK(test, paid_row(FIRST_NUMBER, slot, PERSON, 100));
    }
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_U64(test, total.staffed, 16);
    CHECK_EQ_U64(test, total.unfixed, 0);
    CHECK_EQ_I64(test, total.pay_cents, 1600);
}

static bool crowded_night(void) {
    if (!money_venue_bench_open()) return false;
    for (unsigned index = 0; index < CROWD; index++) {
        if (!event_on(FIRST_NUMBER + index, money_venue_bench_start(NIGHT)) ||
            !paid_row(FIRST_NUMBER + index, 1, PERSON, 100)) {
            return false;
        }
    }
    return true;
}

static void t_a_night_may_hold_any_number_of_events(ctest_t *test) {
    CHECK(test, crowded_night());
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_U64(test, total.staffed, CROWD);
    CHECK_EQ_I64(test, total.pay_cents, CROWD * 100);
}

static void t_only_events_that_start_in_the_span_are_summed(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, event_on(FIRST_NUMBER, money_venue_bench_start(NIGHT) - 1) && paid_row(FIRST_NUMBER, 1, PERSON, 1));
    CHECK(test, event_on(21, money_venue_bench_start(NIGHT)) && paid_row(21, 1, PERSON, 20));
    CHECK(test, event_on(22, money_venue_bench_start(NEXT_NIGHT) - 1) && paid_row(22, 1, PERSON, 300));
    CHECK(test, event_on(23, money_venue_bench_start(NEXT_NIGHT)) && paid_row(23, 1, PERSON, 4000));
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_I64(test, total.pay_cents, 320);
}

static void t_a_shift_without_a_person_costs_nothing_and_may_be_unfixed(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, event_on(FIRST_NUMBER, money_venue_bench_start(NIGHT)));
    CHECK(test, paid_row(FIRST_NUMBER, 1, 0, 900) && paid_row(FIRST_NUMBER, 2, PERSON, MONEY_VENUE_NO_PAY));
    CHECK(test, money_venue_bench_row(FIRST_NUMBER, (money_venue_bench_place){BENCH_DOOR, 3}, STAFF_ROW_ADDED, 0));
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_U64(test, total.staffed, 1);
    CHECK_EQ_U64(test, total.unfixed, 1);
    CHECK_EQ_I64(test, total.pay_cents, 0);
}

static void t_only_fixed_times_count_as_fixed(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, event_on(FIRST_NUMBER, money_venue_bench_start(NIGHT)));
    CHECK(test, money_venue_bench_row(FIRST_NUMBER, (money_venue_bench_place){BENCH_DOOR, 1},
                                      STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED, PERSON));
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_U64(test, total.unfixed, 1);
    CHECK(test, money_venue_bench_row(FIRST_NUMBER, (money_venue_bench_place){BENCH_DOOR, 1},
                                      STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED, PERSON));
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_U64(test, total.unfixed, 0);
}

static void t_the_default_shifts_of_a_planned_event_are_summed(ctest_t *test) {
    money_venue_line many[1] = {{BENCH_BARMAN, WHOLE_DEFAULTS, 0, 0}};
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_defaults(3, many, 1));
    sum_nights(1, 2);
    CHECK_EQ_U64(test, total.unfixed, WHOLE_DEFAULTS);
    CHECK_EQ_U64(test, total.staffed, 0);
}

static bool started_event(void) {
    int64_t start = money_venue_bench_start(1);
    return money_venue_bench_scene() &&
           money_venue_bench_row(1, (money_venue_bench_place){BENCH_BARMAN, 1}, 0, PERSON) &&
           money_venue_bench_frozen(1, 3, start, start + BENCH_HOUR);
}

static bool pays_one_barman(unsigned first, unsigned after) {
    sum_nights(first, after);
    return total.staffed == 1 && total.unfixed == 0 && total.pay_cents == 7000;
}

static void t_a_started_event_counts_once_on_the_night_it_started(ctest_t *test) {
    CHECK(test, started_event());
    CHECK(test, pays_one_barman(1, 2));
    CHECK(test, event_on(1, money_venue_bench_start(NIGHT)));
    CHECK(test, pays_one_barman(1, 2));
    CHECK(test, pays_one_barman(1, NEXT_NIGHT + 1));
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_U64(test, total.staffed, 0);
}

static bool started_with_a_cent(unsigned event) {
    int64_t start = money_venue_bench_start(NIGHT);
    return event_on(event, start) && paid_row(event, 1, PERSON, 1) &&
           money_venue_bench_frozen(event, 3, start, start + BENCH_HOUR);
}

static void t_every_started_event_of_a_night_counts(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, started_with_a_cent(1) && started_with_a_cent(2) && started_with_a_cent(3));
    sum_nights(NIGHT, NEXT_NIGHT);
    CHECK_EQ_U64(test, total.staffed, 3);
    CHECK_EQ_I64(test, total.pay_cents, 3);
}

static void t_a_started_event_the_calendar_dropped_still_counts(ctest_t *test) {
    CHECK(test, started_event());
    CHECK(test, money_venue_bench_remove_event(1));
    CHECK(test, pays_one_barman(1, 2));
}

static void t_nothing_is_summed_without_a_state_or_a_span(ctest_t *test) {
    static const money_venue_shifts_total none;
    money_venue_span backwards = {.from_utc = money_venue_bench_start(NEXT_NIGHT),
                                  .to_utc = money_venue_bench_start(NIGHT)};
    CHECK(test, started_event());
    memset(&total, 0xFF, sizeof total);
    money_venue_shifts_total_between(NULL, &backwards, &total);
    CHECK_EQ_MEM(test, &total, sizeof total, &none, sizeof none);
    memset(&total, 0xFF, sizeof total);
    money_venue_shifts_total_between(money_venue_bench_state(), NULL, &total);
    CHECK_EQ_MEM(test, &total, sizeof total, &none, sizeof none);
    money_venue_shifts_total_between(money_venue_bench_state(), &backwards, &total);
    CHECK_EQ_MEM(test, &total, sizeof total, &none, sizeof none);
    money_venue_shifts_total_between(money_venue_bench_state(), &backwards, NULL);
}

CTEST_SUITE("money_venue_shifts_total",
    {"all_sixteen_shifts_of_an_event_are_summed", t_all_sixteen_shifts_of_an_event_are_summed},
    {"a_night_may_hold_any_number_of_events", t_a_night_may_hold_any_number_of_events},
    {"only_events_that_start_in_the_span_are_summed", t_only_events_that_start_in_the_span_are_summed},
    {"a_shift_without_a_person_costs_nothing_and_may_be_unfixed",
     t_a_shift_without_a_person_costs_nothing_and_may_be_unfixed},
    {"only_fixed_times_count_as_fixed", t_only_fixed_times_count_as_fixed},
    {"the_default_shifts_of_a_planned_event_are_summed", t_the_default_shifts_of_a_planned_event_are_summed},
    {"a_started_event_counts_once_on_the_night_it_started", t_a_started_event_counts_once_on_the_night_it_started},
    {"every_started_event_of_a_night_counts", t_every_started_event_of_a_night_counts},
    {"a_started_event_the_calendar_dropped_still_counts", t_a_started_event_the_calendar_dropped_still_counts},
    {"nothing_is_summed_without_a_state_or_a_span", t_nothing_is_summed_without_a_state_or_a_span})
