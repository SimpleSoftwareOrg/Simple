#ifndef SYSTEMS_MONEY_MONEY_COSTS_GAPS_SRC_COSTS_GAPS_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_GAPS_SRC_COSTS_GAPS_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_gaps/costs_gaps.h"

enum { COSTS_GAPS_DAY_MAX = 84005 - COSTS_MONTH_NIGHTS_CAP, COSTS_GAPS_SHORTEST = 28 };

typedef struct costs_gaps_span {
    const costs_month_input *input;
    costs_month_scratch *scratch;
    int32_t last;
    int32_t upto;
} costs_gaps_span;

__attribute__((warn_unused_result)) int32_t costs_gaps_last(int32_t first);
__attribute__((warn_unused_result)) bool costs_gaps_took_place(const costs_month_input *input, const costs_night_scratch *gathered, int32_t day);
__attribute__((warn_unused_result)) bool costs_gaps_line_skipped(const costs_book *book, uint32_t line, int32_t day);
__attribute__((warn_unused_result)) bool costs_gaps_is_crew(const costs_gaps_span *span, uint32_t line, int32_t day);
__attribute__((warn_unused_result)) const costs_night_row *costs_gaps_row_of(const costs_night *night, uint32_t line);
__attribute__((warn_unused_result)) bool costs_gaps_row_missing(const costs_night_row *row);
__attribute__((warn_unused_result)) uint32_t costs_gaps_first_day(uint32_t nights);
__attribute__((warn_unused_result)) uint32_t costs_gaps_series_match(const costs_night_scratch *gathered, const uint8_t series[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t costs_gaps_line_cost(const costs_gaps_span *span, uint32_t line, int32_t day);
__attribute__((warn_unused_result)) bool costs_gaps_place_filled(const costs_book *book, uint32_t line, int32_t day,
                                                                 const uint8_t event[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t costs_gaps_stored_rates(const costs_book *book);
__attribute__((warn_unused_result)) bool costs_gaps_vat_known(const costs_gaps_span *span, const costs_gap *gap);
__attribute__((warn_unused_result)) bool costs_gaps_same_usual(const costs_fit_usual *left, const costs_fit_usual *right);
__attribute__((warn_unused_result)) bool costs_gaps_same_fit(const costs_fit_result *left, const costs_fit_result *right);
void costs_gaps_key(char out[COSTS_GAP_KEY_BYTES], const char *prefix, uint32_t number, bool two_digits);
void costs_gaps_line_key(char out[COSTS_GAP_KEY_BYTES], uint32_t line, uint32_t first_offset, bool with_day);
void costs_gaps_insert(costs_gaps *out, const costs_gap *gap);

typedef struct costs_gaps_day_masks {
    uint64_t crew;
    uint64_t other;
} costs_gaps_day_masks;

__attribute__((warn_unused_result)) bool costs_gaps_scan_day(const costs_gaps_span *span, int32_t day, costs_gaps_day_masks *masks);
void costs_gaps_take_crew(const costs_gaps_span *span, costs_gaps *out);
void costs_gaps_take_lines(const costs_gaps_span *span, costs_gaps *out);
void costs_gaps_take_nights(const costs_gaps_span *span, costs_gaps *out);
void costs_gaps_take_bills(const costs_gaps_span *span, costs_gaps *out);

#endif
