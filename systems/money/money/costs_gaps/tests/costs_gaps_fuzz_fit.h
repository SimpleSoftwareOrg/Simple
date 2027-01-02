#ifndef SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_FUZZ_FIT_H
#define SYSTEMS_MONEY_MONEY_COSTS_GAPS_TESTS_COSTS_GAPS_FUZZ_FIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_fuzz_split.h"

typedef struct model_night {
    uint64_t crew_mask;
    uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES];
    uint32_t n_series;
    bool over;
    bool took_place;
} model_night;

__attribute__((warn_unused_result)) bool model_rate_later(uint32_t line, int32_t day, int32_t last,
                                                          const model_night *night);
__attribute__((warn_unused_result)) bool model_usual_later(uint32_t line, int32_t day, int32_t last,
                                                           const model_night *night);
void gaps_model_suggest(uint32_t line, const model_night *nights, costs_gap *gap);

#endif
