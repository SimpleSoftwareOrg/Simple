#ifndef SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_FUZZ_SPLIT_H
#define SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_FUZZ_SPLIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

typedef struct fuzz_gap_list {
    costs_gap *items;
    uint32_t count;
} fuzz_gap_list;

__attribute__((warn_unused_result)) uint32_t model_first_bit(uint32_t mask);
__attribute__((warn_unused_result)) uint32_t model_count_bits(uint32_t mask);
void model_sort_gaps(costs_gap *list, uint32_t count);
void model_emit_crew_parts(fuzz_gap_list *out, costs_gap base, uint32_t nights);
__attribute__((warn_unused_result)) uint32_t model_take_part(const costs_gap *base, uint32_t remaining, bool crew, uint32_t *entries);
__attribute__((warn_unused_result)) bool model_line_use_day(uint32_t line, uint32_t nights);
__attribute__((warn_unused_result)) bool model_gap_vat_known(const costs_gap *gap);
__attribute__((warn_unused_result)) bool model_same_fit(const costs_fit_result *left, const costs_fit_result *right);
__attribute__((warn_unused_result)) bool model_same_crew_fit(uint64_t mask, int32_t first_day, int32_t other_day);
__attribute__((warn_unused_result)) uint32_t model_line_group(uint32_t line, uint32_t remaining, uint32_t start);
__attribute__((warn_unused_result)) bool model_events_agree(uint32_t line, int32_t day,
                                                              const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                                                              uint32_t n_series);
__attribute__((warn_unused_result)) bool model_day_priced(uint32_t line, int32_t day,
                                                          const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                                                          uint32_t n_series);
void gaps_model_run(int32_t tonight, costs_gaps *out);

#endif
