#include "systems/money/money/costs_gaps/tests/costs_gaps_line_seed.h"

#include <stddef.h>

uint32_t gaps_seed_three_event_nights(void) {
    uint32_t line;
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
    return line;
}

void gaps_fill_eight_event_nights(uint32_t line) {
    for (uint8_t day = 0; day < 8; day++) {
        for (uint8_t index = 1; index <= 3; index++) {
            (void)gaps_entry((gaps_said){.line = line, .day = GAPS_JAN + day,
                                         .event = (uint8_t)(day * 3u + index), .cents = 5000});
        }
    }
}

void gaps_seed_weekday_split(void) {
    uint32_t line;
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
}

void gaps_seed_series_split(void) {
    uint32_t line;
    uint32_t fact;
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
}

bool gaps_match_night_cents(const costs_gap *gap, uint32_t nights, int64_t cents) {
    return gap != NULL && gap->nights == nights && gap->each_cents == cents;
}

bool gaps_match_cents(const costs_gap *gap, int64_t cents) {
    return gap != NULL && gap->each_cents == cents;
}

costs_fit_ask gaps_seed_later_non_ended_vat(void) {
    uint32_t line;
    uint32_t end_fact;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    (void)gaps_rate_from(line, GAPS_JAN + 9, 5000, 1u << 5);
    gaps_book.rate[2].said.vat = 2000u;
    gaps_event(1, GAPS_JAN + 14, 1);
    return (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                           .day = GAPS_JAN + 14, .month_last = GAPS_LAST_JAN};
}

costs_fit_ask gaps_seed_ended_no_later_vat(void) {
    uint32_t line;
    uint32_t end_fact;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    return (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                           .day = GAPS_JAN + 14, .month_last = GAPS_LAST_JAN};
}

costs_fit_ask gaps_seed_two_paid_vat(void) {
    uint32_t line;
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
    return (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                           .day = GAPS_JAN + 2, .month_last = GAPS_LAST_JAN};
}

costs_fit_ask gaps_seed_ended_prior_rate(void) {
    uint32_t line;
    uint32_t end_fact;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    (void)gaps_rate_from(line, GAPS_JAN + 9, 5000, 1u << 5);
    (void)gaps_usual_from(line, GAPS_JAN + 9, 16, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 14, 1);
    return (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                           .day = GAPS_JAN + 14, .month_last = GAPS_LAST_JAN};
}

costs_fit_ask gaps_seed_none_override_rate(void) {
    uint32_t line;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_SINCE, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(line, GAPS_JAN - 5, 0, 0);
    gaps_book.rate[1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    (void)gaps_usual_from(line, GAPS_SINCE, 8, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN, 1);
    return (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                           .day = GAPS_JAN, .month_last = GAPS_LAST_JAN};
}

costs_fit_ask gaps_seed_zero_override_usual(void) {
    uint32_t line;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(line, GAPS_SINCE, 8, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(line, GAPS_JAN - 5, 0, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN, 1);
    return (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                           .day = GAPS_JAN, .month_last = GAPS_LAST_JAN};
}

uint32_t gaps_seed_none_rate_events(void) {
    uint32_t line;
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
    return line;
}
