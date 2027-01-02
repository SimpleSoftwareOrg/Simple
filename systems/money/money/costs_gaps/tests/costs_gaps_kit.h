#ifndef SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_KIT_H
#define SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_KIT_H

#include <stdint.h>

#include "systems/money/money/costs_gaps/costs_gaps.h"

enum { GAPS_JAN = 20819, GAPS_LAST_JAN = 20849, GAPS_FEB = 20850, GAPS_DEC = 20788, GAPS_SINCE = 20700 };

typedef struct gaps_said {
    uint32_t line;
    int32_t day;
    uint8_t event;
    uint8_t part;
    uint8_t state;
    int64_t cents;
    uint16_t vat;
} gaps_said;

extern costs_book gaps_book;
extern money_venue_venue gaps_venue;
extern money_sales_shared_sales gaps_sales;

void gaps_kit_reset(void);
void gaps_id(uint8_t out[MONEY_COSTS_ID_BYTES], uint8_t number);
__attribute__((warn_unused_result)) uint32_t gaps_line(uint8_t how, uint8_t result, int32_t added_day);
void gaps_rate_add(uint32_t line, int32_t since, int64_t cents, uint8_t days);
__attribute__((warn_unused_result)) uint32_t gaps_rate_from(uint32_t line, int32_t since, int64_t cents, uint8_t days);
void gaps_rate_series(uint32_t fact, uint8_t series);
void gaps_rate_est(uint32_t fact, uint16_t vat);
void gaps_rate_state(uint32_t fact, uint8_t state);
void gaps_usual_add(uint32_t line, int32_t since, uint32_t number, uint8_t days);
__attribute__((warn_unused_result)) uint32_t gaps_usual_from(uint32_t line, int32_t since, uint32_t number, uint8_t days);
void gaps_usual_series(uint32_t fact, uint8_t series);
__attribute__((warn_unused_result)) uint32_t gaps_position(uint32_t line, uint8_t position, int32_t since);
void gaps_entry_add(gaps_said given);
__attribute__((warn_unused_result)) uint32_t gaps_entry(gaps_said given);
__attribute__((warn_unused_result)) uint32_t gaps_bill(gaps_said given);
void gaps_event(uint8_t number, int32_t day, uint8_t series);
void gaps_cancel(uint8_t number);
void gaps_sale(int32_t day, int64_t bar);
void gaps_day_said(int32_t day, uint8_t state);
void gaps_shift(uint8_t event, uint8_t position, uint32_t person, int32_t pay_cents);
__attribute__((warn_unused_result)) const costs_gaps *gaps_run(int32_t first, int32_t tonight);
__attribute__((warn_unused_result)) const costs_month *gaps_month_run(int32_t first, int32_t tonight);
__attribute__((warn_unused_result)) const costs_gap *gaps_get(const costs_gaps *gaps, const char *key);

#endif
