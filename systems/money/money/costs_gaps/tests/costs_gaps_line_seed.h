#ifndef SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_LINE_SEED_H
#define SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_LINE_SEED_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

__attribute__((warn_unused_result)) uint32_t gaps_seed_three_event_nights(void);
void gaps_fill_eight_event_nights(uint32_t line);
void gaps_seed_weekday_split(void);
void gaps_seed_series_split(void);
__attribute__((warn_unused_result)) bool gaps_match_night_cents(const costs_gap *gap, uint32_t nights, int64_t cents);
__attribute__((warn_unused_result)) bool gaps_match_cents(const costs_gap *gap, int64_t cents);
__attribute__((warn_unused_result)) costs_fit_ask gaps_seed_later_non_ended_vat(void);
__attribute__((warn_unused_result)) costs_fit_ask gaps_seed_ended_no_later_vat(void);
__attribute__((warn_unused_result)) costs_fit_ask gaps_seed_two_paid_vat(void);
__attribute__((warn_unused_result)) costs_fit_ask gaps_seed_ended_prior_rate(void);
__attribute__((warn_unused_result)) costs_fit_ask gaps_seed_none_override_rate(void);
__attribute__((warn_unused_result)) costs_fit_ask gaps_seed_zero_override_usual(void);
__attribute__((warn_unused_result)) uint32_t gaps_seed_none_rate_events(void);

#endif
