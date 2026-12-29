#ifndef SYSTEMS_MONEY_MONEY_COSTS_MONTH_TESTS_COSTS_MONTH_KIT_H
#define SYSTEMS_MONEY_MONEY_COSTS_MONTH_TESTS_COSTS_MONTH_KIT_H

#include <stdint.h>

#include "systems/money/money/costs_month/costs_month.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

enum { KIT_JANUARY = 20819, KIT_FEBRUARY = 20850, KIT_MARCH = 20878, KIT_DECEMBER = 20788, KIT_LAST_OF_JANUARY = 20849 };

extern costs_month_goods kit_goods;

void kit_month_reset(void);
__attribute__((warn_unused_result)) uint32_t kit_month_line(uint8_t result, int64_t cents);
void kit_night_income(int32_t day, uint8_t event, int64_t bar);
__attribute__((warn_unused_result)) const costs_month *kit_month(int32_t first, int32_t tonight);
__attribute__((warn_unused_result)) const costs_month_night *kit_night_row(const costs_month *month, int32_t day);
__attribute__((warn_unused_result)) const costs_night_row *kit_month_row(const costs_month *month, uint32_t line);

#endif
