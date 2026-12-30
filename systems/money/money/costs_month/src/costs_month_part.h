#ifndef SYSTEMS_MONEY_MONEY_COSTS_MONTH_SRC_COSTS_MONTH_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_MONTH_SRC_COSTS_MONTH_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_month/costs_month.h"

enum { COSTS_MONTH_DAY_MAX = 84005 - COSTS_MONTH_NIGHTS_CAP };

void costs_month_add(costs_month *out, int64_t *sum, int64_t cents);
void costs_month_add_below(costs_month *out, const costs_night_row *row);
void costs_month_take_nights(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out);
void costs_month_take_ahead(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out, int32_t day);
void costs_month_take_rows(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out);
void costs_month_decide(const costs_month_input *input, costs_month *out);
__attribute__((warn_unused_result)) int32_t costs_month_last(int32_t first);
__attribute__((warn_unused_result)) uint32_t costs_month_live_days_after(const costs_month_input *input, int32_t last);
void costs_month_gather_said(const costs_book *book, int32_t first, costs_month_said *said);
__attribute__((warn_unused_result)) bool costs_month_amount_missing(const costs_month_said *said, const costs_book *book, uint32_t line, int32_t first);

#endif
