#ifndef SYSTEMS_MONEY_MONEY_COSTS_NIGHT_SRC_COSTS_NIGHT_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_NIGHT_SRC_COSTS_NIGHT_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_night/costs_night.h"

enum { COSTS_NIGHT_DAY_MAX = 84005 };

typedef void (*costs_night_visit)(void *context, const costs_night_place *place);

typedef struct costs_night_walk {
    const costs_night_input *input;
    costs_night_scratch *scratch;
    uint32_t line;
    costs_night_visit visit;
    void *context;
} costs_night_walk;

__attribute__((warn_unused_result)) bool costs_night_day_fits(int32_t day);
__attribute__((warn_unused_result)) bool costs_night_wants(const costs_night_input *input, const uint8_t event[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) costs_event costs_night_event_met(const costs_night_scratch *scratch);
__attribute__((warn_unused_result)) uint32_t costs_night_shifts_alone(const costs_night_input *input, costs_night_scratch *scratch);
void costs_night_walk_line(const costs_night_walk *walk);
void costs_night_walk_month(const costs_night_walk *walk);
void costs_night_take_till(costs_night_till *till, int64_t gross, uint16_t vat, bool said);
void costs_night_take_income(const costs_night_input *input, costs_night *out);
void costs_night_take_rows(const costs_night_input *input, costs_night_scratch *scratch, costs_night *out);
void costs_night_take_loose(const costs_night_input *input, const costs_night_scratch *scratch, costs_night *out);

#endif
