#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static void t_silent_early_nights_before_first_rate_and_usual_are_a_gap(ctest_t *test) {
    uint32_t clean;
    const costs_month *month;
    const costs_gaps *gaps;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 24, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 1, 1);
    gaps_event(2, GAPS_JAN + 8, 1);
    gaps_event(3, GAPS_JAN + 15, 1);
    month = gaps_month_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, month->n_unknown_rows, 0);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_NIGHT_COST, 0);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    gap = gaps_get(gaps, "line-1");
    CHECK_EQ_U64(test, gaps->count, 1);
    CHECK(test, gap != NULL);
    CHECK_EQ_U64(test, gap->kind, COSTS_GAP_LINE);
    CHECK_EQ_U64(test, gap->nights, (1u << 1) | (1u << 8));
    CHECK(test, gap->suggested);
    CHECK_EQ_U64(test, gap->each_number, 24);
    CHECK_EQ_I64(test, gap->each_cents, 6000);
    CHECK_EQ_I64(test, gap->since_day, GAPS_JAN + 14);
}

static void t_rate_before_month_and_usual_later_combines_suggestion(ctest_t *test) {
    uint32_t clean;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_DEC, 1200, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 10, 20, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 2, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 5), "line-1");
    CHECK(test, gap != NULL);
    CHECK(test, gap->suggested);
    CHECK_EQ_U64(test, gap->each_number, 20);
    CHECK_EQ_I64(test, gap->each_cents, 6000);
    CHECK_EQ_I64(test, gap->since_day, GAPS_JAN + 10);
}

static void t_suggestion_uses_prior_rate_when_none_blocks_month(ctest_t *test) {
    uint32_t dj;
    uint32_t block;
    const costs_gap *gap;
    gaps_kit_reset();
    dj = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(dj, GAPS_DEC, 15000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(dj, GAPS_DEC, 4, MONEY_COSTS_WEEKDAYS_ALL);
    block = gaps_rate_from(dj, GAPS_JAN, 0, 0);
    gaps_book.rate[gaps_book.n_rates - 1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    (void)block;
    gaps_event(1, GAPS_JAN + 2, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 10), "line-1");
    CHECK(test, gap != NULL);
    CHECK(test, !gap->suggested);
    CHECK_EQ_U64(test, gap->each_number, 0);
    CHECK_EQ_I64(test, gap->each_cents, 0);
}

static void t_no_suggestion_without_usual_or_for_share_of_door(ctest_t *test) {
    uint32_t hourly;
    uint32_t door_share;
    const costs_gaps *gaps;
    gaps_kit_reset();
    hourly = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    door_share = gaps_line(MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(hourly, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(door_share, GAPS_JAN + 10, 2000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 2, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK(test, gaps_get(gaps, "line-1") != NULL && !gaps_get(gaps, "line-1")->suggested);
    CHECK(test, gaps_get(gaps, "line-2") != NULL && !gaps_get(gaps, "line-2")->suggested);
}

static void t_weekday_and_series_filter_silent_rate_and_once_skipped(ctest_t *test) {
    uint32_t fri_line;
    uint32_t ser_line;
    uint32_t once_line;
    uint32_t fact;
    const costs_gaps *gaps;
    gaps_kit_reset();
    fri_line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    ser_line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    once_line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_ONCE, GAPS_SINCE);
    (void)gaps_rate_from(fri_line, GAPS_JAN + 14, 5000, 1u << 4);
    fact = gaps_rate_from(ser_line, GAPS_JAN + 14, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(fact, 9);
    (void)gaps_rate_from(once_line, GAPS_JAN + 14, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 2, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 0);
    gaps_event(2, GAPS_JAN + 7, 9);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK_EQ_U64(test, gaps_get(gaps, "line-1")->nights, 1u << 7);
    CHECK_EQ_U64(test, gaps_get(gaps, "line-2")->nights, 1u << 7);
}

static void t_same_day_end_and_none_suppress_silent_gap(ctest_t *test) {
    uint32_t sound;
    uint32_t lights;
    uint32_t end_fact;
    gaps_kit_reset();
    sound = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    lights = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(sound, GAPS_JAN + 14, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(sound, GAPS_JAN + 14, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    (void)gaps_rate_from(lights, GAPS_JAN + 14, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(lights, GAPS_JAN + 14, 0, 0);
    gaps_book.rate[gaps_book.n_rates - 1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    gaps_event(1, GAPS_JAN + 1, 1);
    CHECK_EQ_U64(test, gaps_month_run(GAPS_JAN, GAPS_JAN + 20)->n_unknown_rows, 0);
    CHECK_EQ_U64(test, gaps_run(GAPS_JAN, GAPS_JAN + 20)->count, 0);
}

static void t_usual_zero_clears_earlier_usual(ctest_t *test) {
    uint32_t clean;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 24, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 0, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 8, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL);
    if (gap != NULL) CHECK(test, !gap->suggested);
}

static void t_suggestion_checks_weekday_and_all_events(ctest_t *test) {
    uint32_t clean;
    uint32_t fact;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 1000, 1u << 4);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 3000, 1u << 5);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 4, 1u << 5);
    gaps_event(1, GAPS_JAN, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && !gap->suggested);
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    fact = gaps_rate_from(clean, GAPS_JAN + 8, 2000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(fact, 2);
    (void)gaps_rate_from(clean, GAPS_JAN + 27, 9000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_usual_series(gaps_usual_from(clean, GAPS_JAN + 8, 4, MONEY_COSTS_WEEKDAYS_ALL), 2);
    gaps_event(1, GAPS_JAN + 7, 1);
    gaps_event(2, GAPS_JAN + 7, 2);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && gap->suggested);
    CHECK_EQ_I64(test, gap->each_cents, 2000);
}

static void t_conflicting_vat_or_paid_gives_no_suggestion(ctest_t *test) {
    uint32_t clean;
    uint32_t first_rate;
    uint32_t second_rate;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    first_rate = gaps_rate_from(clean, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(first_rate, 1);
    gaps_book.rate[0].said.vat = 2000;
    gaps_book.rate[0].said.paid = MONEY_COSTS_PAID_CASH;
    second_rate = gaps_rate_from(clean, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(second_rate, 2);
    gaps_book.rate[1].said.vat = 2000;
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_BANK;
    (void)gaps_usual_from(clean, GAPS_JAN + 10, 4, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 7, 1);
    gaps_event(2, GAPS_JAN + 7, 2);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && !gap->suggested);
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_CASH;
    gaps_book.rate[1].said.vat = 0;
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && !gap->suggested);
}

static void t_thirty_nights_split_and_keep_later_key_after_first(ctest_t *test) {
    uint32_t clean;
    const costs_gaps *gaps;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_JAN + 30, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 30, 24, MONEY_COSTS_WEEKDAYS_ALL);
    for (uint8_t day = 0; day < 30; day++) gaps_event((uint8_t)(day + 1u), GAPS_JAN + day, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_LAST_JAN + 1);
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK_EQ_STR(test, gaps->gap[0].key, "line-1");
    CHECK_EQ_U64(test, gaps->gap[0].nights, (1u << 24) - 1u);
    CHECK_EQ_STR(test, gaps->gap[1].key, "line-1-25");
    CHECK_EQ_U64(test, gaps->gap[1].nights, ((1u << 6) - 1u) << 24);
    for (int32_t day = 0; day < 24; day++) {
        (void)gaps_entry((gaps_said){.line = clean, .day = GAPS_JAN + day, .cents = 6000});
    }
    gaps = gaps_run(GAPS_JAN, GAPS_LAST_JAN + 1);
    CHECK_EQ_U64(test, gaps->count, 1);
    CHECK(test, gaps_get(gaps, "line-1") == NULL);
    CHECK(test, gaps_get(gaps, "line-1-25") != NULL);
    CHECK_EQ_U64(test, gaps_get(gaps, "line-1-25")->nights, ((1u << 6) - 1u) << 24);
}

static void t_per_person_event_splits_by_live_events(ctest_t *test) {
    uint32_t line;
    const costs_gaps *gaps;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_SINCE, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    for (uint8_t day = 0; day < 10; day++) {
        gaps_event((uint8_t)(day * 3u + 1u), GAPS_JAN + day, 1);
        gaps_event((uint8_t)(day * 3u + 2u), GAPS_JAN + day, 1);
        gaps_event((uint8_t)(day * 3u + 3u), GAPS_JAN + day, 1);
    }
    gaps_event(31, GAPS_JAN, 1);
    gaps_cancel(31);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK_EQ_STR(test, gaps->gap[0].key, "line-1");
    CHECK_EQ_U64(test, gaps->gap[0].nights, 0xffu);
    CHECK_EQ_U64(test, gaps->gap[0].entries, 24u);
    CHECK_EQ_STR(test, gaps->gap[1].key, "line-1-09");
    CHECK_EQ_U64(test, gaps->gap[1].nights, 0x300u);
    CHECK_EQ_U64(test, gaps->gap[1].entries, 6u);
    (void)gaps_entry((gaps_said){.line = line, .day = GAPS_JAN + 8, .event = 25, .cents = 5000});
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->gap[1].entries, 5u);
    for (uint8_t day = 0; day < 8; day++) {
        for (uint8_t idx = 1; idx <= 3; idx++) {
            (void)gaps_entry((gaps_said){.line = line, .day = GAPS_JAN + day,
                                         .event = (uint8_t)(day * 3u + idx), .cents = 5000});
        }
    }
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 1);
    CHECK(test, gaps_get(gaps, "line-1") == NULL && gaps_get(gaps, "line-1-09") != NULL);
}

static void t_vat_known_checks_rates_conflicts_and_zero_only(ctest_t *test) {
    uint32_t zero_line;
    uint32_t vat_line;
    uint32_t mix_line;
    uint32_t r1;
    uint32_t r2;
    const costs_gaps *gaps;
    gaps_kit_reset();
    zero_line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    vat_line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    mix_line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(zero_line, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    r1 = gaps_rate_from(vat_line, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_book.rate[gaps_book.n_rates - 1u].said.vat = 1900u;
    r1 = gaps_rate_from(mix_line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(r1, 1u);
    gaps_book.rate[gaps_book.n_rates - 1u].said.vat = 1900u;
    r2 = gaps_rate_from(mix_line, GAPS_JAN, 0, 0);
    gaps_rate_series(r2, 2u);
    gaps_book.rate[gaps_book.n_rates - 1u].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    gaps_event(1, GAPS_JAN + 2, 1u);
    gaps_event(2, GAPS_JAN + 2, 2u);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK(test, gaps_get(gaps, "line-1") != NULL && gaps_get(gaps, "line-1")->vat_known);
    CHECK(test, gaps_get(gaps, "line-2") != NULL && gaps_get(gaps, "line-2")->vat_known);
    CHECK(test, gaps_get(gaps, "line-3") != NULL && !gaps_get(gaps, "line-3")->vat_known);
}

static void t_vat_known_allows_amount_only_difference_not_vat_or_paid(ctest_t *test) {
    uint32_t line;
    uint32_t r1;
    uint32_t r2;
    const costs_gaps *gaps;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    r1 = gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(r1, 1u);
    gaps_book.rate[0].said.vat = 2000u;
    gaps_book.rate[0].said.paid = MONEY_COSTS_PAID_CASH;
    r2 = gaps_rate_from(line, GAPS_JAN, 2000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(r2, 2u);
    gaps_book.rate[1].said.vat = 2000u;
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_CASH;
    gaps_event(1, GAPS_JAN + 2, 1u);
    gaps_event(2, GAPS_JAN + 2, 2u);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK(test, gaps_get(gaps, "line-1") != NULL && gaps_get(gaps, "line-1")->vat_known);
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_BANK;
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK(test, gaps_get(gaps, "line-1") != NULL && gaps_get(gaps, "line-1")->vat_known);
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_CASH;
    gaps_book.rate[1].said.vat = 900u;
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK(test, gaps_get(gaps, "line-1") != NULL && !gaps_get(gaps, "line-1")->vat_known);
}

static void t_different_weekday_or_series_fits_split_line_gaps(ctest_t *test) {
    uint32_t line;
    uint32_t fact;
    const costs_gaps *gaps;
    const costs_gap *sat;
    const costs_gap *sun;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 1000, 1u << 5);
    gaps_book.rate[0].said.vat = 2000u;
    gaps_book.rate[0].said.paid = MONEY_COSTS_PAID_CASH;
    (void)gaps_rate_from(line, GAPS_JAN, 2500, 1u << 6);
    gaps_book.rate[1].said.vat = 0u;
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_BANK;
    (void)gaps_usual_from(line, GAPS_JAN + 10, 16, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 1, 1);
    gaps_event(2, GAPS_JAN + 2, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    sat = gaps_get(gaps, "line-1");
    sun = gaps_get(gaps, "line-1-03");
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK(test, sat != NULL && sat->nights == (1u << 1) && sat->each_cents == 4000);
    CHECK(test, sun != NULL && sun->nights == (1u << 2) && sun->each_cents == 10000);
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    fact = gaps_rate_from(line, GAPS_JAN, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(fact, 1);
    gaps_book.rate[0].said.vat = 2000u;
    gaps_book.rate[0].said.paid = MONEY_COSTS_PAID_CASH;
    fact = gaps_rate_from(line, GAPS_JAN, 25000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(fact, 2);
    gaps_book.rate[1].said.vat = 0u;
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_BANK;
    (void)gaps_usual_from(line, GAPS_JAN + 10, 8, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 1, 1);
    gaps_event(2, GAPS_JAN + 2, 2);
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    sat = gaps_get(gaps, "line-1");
    sun = gaps_get(gaps, "line-1-03");
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK(test, sat != NULL && sat->each_cents == 20000);
    CHECK(test, sun != NULL && sun->each_cents == 50000);
}

static void t_vat_known_later_non_ended_and_two_paid(ctest_t *test) {
    uint32_t line;
    uint32_t end_fact;
    uint16_t vat = 999u;
    uint8_t paid = 99u;
    costs_fit_ask ask;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    (void)gaps_rate_from(line, GAPS_JAN + 9, 5000, 1u << 5);
    gaps_book.rate[2].said.vat = 2000u;
    gaps_event(1, GAPS_JAN + 14, 1);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN + 14, .month_last = GAPS_LAST_JAN};
    CHECK(test, !costs_gaps_all_rates_zero_vat(&gaps_book, line));
    CHECK(test, costs_gaps_vat_of(&ask, &vat, &paid) && vat == 2000u && paid == MONEY_COSTS_PAID_UNSAID);
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN + 14, .month_last = GAPS_LAST_JAN};
    CHECK(test, !costs_gaps_all_rates_zero_vat(&gaps_book, line));
    CHECK(test, !costs_gaps_vat_of(&ask, &vat, &paid));
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    gaps_rate_series(gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL), 1u);
    gaps_book.rate[0].said.vat = 2000u;
    gaps_book.rate[0].said.paid = MONEY_COSTS_PAID_CASH;
    gaps_rate_series(gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL), 2u);
    gaps_book.rate[1].said.vat = 2000u;
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_BANK;
    gaps_event(1, GAPS_JAN + 2, 1u);
    gaps_event(2, GAPS_JAN + 2, 2u);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN + 2, .month_last = GAPS_LAST_JAN};
    CHECK(test, costs_gaps_vat_of(&ask, &vat, &paid) && vat == 2000u && paid == MONEY_COSTS_PAID_UNSAID);
}

static void t_ended_or_overridden_prior_price_never_suggested(ctest_t *test) {
    uint32_t line;
    uint32_t end_fact;
    costs_fit_ask ask;
    costs_fit_result fit;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    (void)gaps_rate_from(line, GAPS_JAN + 9, 5000, 1u << 5);
    (void)gaps_usual_from(line, GAPS_JAN + 9, 16, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 14, 1);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN + 14, .month_last = GAPS_LAST_JAN};
    fit = costs_gaps_fit(&ask);
    CHECK_EQ_U64(test, fit.rate.from, COSTS_FIT_FROM_NONE);
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_SINCE, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(line, GAPS_JAN - 5, 0, 0);
    gaps_book.rate[1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    (void)gaps_usual_from(line, GAPS_SINCE, 8, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN, 1);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN, .month_last = GAPS_LAST_JAN};
    fit = costs_gaps_fit(&ask);
    CHECK_EQ_U64(test, fit.rate.from, COSTS_FIT_FROM_NONE);
    CHECK(test, !gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 2), "line-1")->suggested);
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(line, GAPS_SINCE, 8, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(line, GAPS_JAN - 5, 0, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN, 1);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN, .month_last = GAPS_LAST_JAN};
    fit = costs_gaps_fit(&ask);
    CHECK_EQ_U64(test, fit.usual.from, COSTS_FIT_FROM_NONE);
}

static void t_event_order_with_none_rate_gives_same_fit(ctest_t *test) {
    uint32_t line;
    costs_fit_ask left;
    costs_fit_ask right;
    costs_fit_result lf;
    costs_fit_result rf;
    const costs_gaps *gaps;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    gaps_rate_series(gaps_rate_from(line, GAPS_JAN, 10000, MONEY_COSTS_WEEKDAYS_ALL), 1u);
    gaps_book.rate[0].said.vat = 2000u;
    gaps_book.rate[0].said.paid = MONEY_COSTS_PAID_CASH;
    gaps_rate_series(gaps_rate_from(line, GAPS_JAN, 0, 0), 2u);
    gaps_book.rate[1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    gaps_event(1u, GAPS_JAN + 1, 1u);
    gaps_event(2u, GAPS_JAN + 1, 2u);
    gaps_event(3u, GAPS_JAN + 2, 2u);
    gaps_event(4u, GAPS_JAN + 2, 1u);
    left = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                           .day = GAPS_JAN + 1, .month_last = GAPS_LAST_JAN};
    right = left;
    right.day = GAPS_JAN + 2;
    lf = costs_gaps_fit(&left);
    rf = costs_gaps_fit(&right);
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    CHECK(test, lf.rate.two_paid && rf.rate.two_paid);
    CHECK_EQ_U64(test, lf.rate.paid, MONEY_COSTS_PAID_UNSAID);
    CHECK_EQ_U64(test, rf.rate.paid, MONEY_COSTS_PAID_UNSAID);
    CHECK_EQ_U64(test, gaps->count, 1u);
    CHECK_EQ_U64(test, gaps->gap[0].nights, (1u << 1) | (1u << 2));
}

CTEST_SUITE("costs_gaps_line",
            {"silent_early_nights_before_first_rate_and_usual_are_a_gap",
             t_silent_early_nights_before_first_rate_and_usual_are_a_gap},
            {"rate_before_month_and_usual_later_combines_suggestion",
             t_rate_before_month_and_usual_later_combines_suggestion},
            {"suggestion_uses_prior_rate_when_none_blocks_month", t_suggestion_uses_prior_rate_when_none_blocks_month},
            {"no_suggestion_without_usual_or_for_share_of_door", t_no_suggestion_without_usual_or_for_share_of_door},
            {"weekday_and_series_filter_silent_rate_and_once_skipped",
             t_weekday_and_series_filter_silent_rate_and_once_skipped},
            {"same_day_end_and_none_suppress_silent_gap", t_same_day_end_and_none_suppress_silent_gap},
            {"usual_zero_clears_earlier_usual", t_usual_zero_clears_earlier_usual},
            {"suggestion_checks_weekday_and_all_events", t_suggestion_checks_weekday_and_all_events},
            {"conflicting_vat_or_paid_gives_no_suggestion", t_conflicting_vat_or_paid_gives_no_suggestion},
            {"thirty_nights_split_and_keep_later_key_after_first", t_thirty_nights_split_and_keep_later_key_after_first},
            {"per_person_event_splits_by_live_events", t_per_person_event_splits_by_live_events},
            {"vat_known_checks_rates_conflicts_and_zero_only", t_vat_known_checks_rates_conflicts_and_zero_only},
            {"vat_known_allows_amount_only_difference_not_vat_or_paid",
             t_vat_known_allows_amount_only_difference_not_vat_or_paid},
            {"different_weekday_or_series_fits_split_line_gaps",
             t_different_weekday_or_series_fits_split_line_gaps},
            {"vat_known_later_non_ended_and_two_paid", t_vat_known_later_non_ended_and_two_paid},
            {"ended_or_overridden_prior_price_never_suggested",
             t_ended_or_overridden_prior_price_never_suggested},
            {"event_order_with_none_rate_gives_same_fit", t_event_order_with_none_rate_gives_same_fit})
