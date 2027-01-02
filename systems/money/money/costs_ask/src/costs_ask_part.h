#ifndef SYSTEMS_MONEY_MONEY_COSTS_ASK_SRC_COSTS_ASK_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_ASK_SRC_COSTS_ASK_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_ask/costs_ask.h"
#include "systems/money/money/costs_words/costs_words.h"

typedef struct costs_ask_from {
    int32_t since;
    uint8_t days;
    uint8_t series[MONEY_COSTS_ID_BYTES];
} costs_ask_from;

typedef struct costs_ask_old {
    int64_t low;
    int64_t high;
    uint32_t nights;
    uint32_t none;
    uint32_t since_nights;
} costs_ask_old;

__attribute__((warn_unused_result)) bool costs_ask_series(costs_ask_work *work, uint8_t series[MONEY_COSTS_ID_BYTES]);

void costs_ask_add(costs_ask_work *work);
void costs_ask_rename(costs_ask_work *work);
void costs_ask_position(costs_ask_work *work);
void costs_ask_rate(costs_ask_work *work);
void costs_ask_usual(costs_ask_work *work);
void costs_ask_vat(costs_ask_work *work);
void costs_ask_person(costs_ask_work *work);
void costs_ask_day(costs_ask_work *work);
void costs_ask_list(costs_ask_work *work);
void costs_ask_rate_back(costs_ask_work *work);
void costs_ask_usual_back(costs_ask_work *work);
void costs_ask_vat_back(costs_ask_work *work);
__attribute__((warn_unused_result)) uint32_t costs_ask_newest_income(const costs_book *book);

__attribute__((warn_unused_result)) costs_ask_old costs_ask_rate_changes(const costs_ask_work *work, const money_costs_rate_set *said);
void costs_ask_put_rate_changes(costs_ask_work *work, const money_costs_rate_set *said, const costs_ask_old *old);
void costs_ask_usual_effect(costs_ask_work *work, const money_costs_usual_set *said);
void costs_ask_position_effect(costs_ask_work *work, const money_costs_position_set *said);
void costs_ask_person_effect(costs_ask_work *work, const money_costs_person_set *said);
void costs_ask_vat_effect(costs_ask_work *work, const money_costs_income_vat_set *said);

#endif
