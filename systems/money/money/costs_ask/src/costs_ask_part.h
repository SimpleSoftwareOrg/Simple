#ifndef SYSTEMS_MONEY_MONEY_COSTS_ASK_SRC_COSTS_ASK_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_ASK_SRC_COSTS_ASK_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/money/money/costs_ask/costs_ask.h"
#include "systems/money/money/costs_words/costs_words.h"

typedef struct costs_ask_work {
    const costs_ask_in *input;
    costs_ask_plan *plan;
    core_buf_t *text;
    bool confirmed;
    bool has_seen;
    bool back;
    int64_t seen;
} costs_ask_work;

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

bool costs_ask_known(costs_ask_work *work, const char *const *names, uint8_t count);
bool costs_ask_date(costs_ask_work *work, const char *name, int32_t *day);
bool costs_ask_string(costs_ask_work *work, const char *name, core_str_t *value, const char *missing);
bool costs_ask_flag(costs_ask_work *work, const char *name);
bool costs_ask_hundredths(costs_ask_work *work, const char *name, int64_t high, int64_t *value);
bool costs_ask_words(costs_ask_work *work, const char *name, uint32_t most, core_str_t *value);
bool costs_ask_days(costs_ask_work *work, uint8_t *days);
bool costs_ask_series(costs_ask_work *work, uint8_t series[MONEY_COSTS_ID_BYTES]);

void costs_ask_refuse(costs_ask_work *work, const char *words);
void costs_ask_refuse_name(costs_ask_work *work, const char *words, core_str_t name);
void costs_ask_unchanged(costs_ask_work *work);
uint32_t costs_ask_line(costs_ask_work *work, const char *argument);
bool costs_ask_settle(costs_ask_work *work, uint32_t current);
bool costs_ask_room(costs_ask_work *work, uint32_t used, uint32_t cap, uint32_t more);
uint32_t costs_ask_next(const costs_ask_work *work);

void costs_ask_add(costs_ask_work *work);
void costs_ask_rename(costs_ask_work *work);
void costs_ask_position(costs_ask_work *work);
void costs_ask_rate(costs_ask_work *work);
void costs_ask_usual(costs_ask_work *work);
void costs_ask_vat(costs_ask_work *work);
void costs_ask_person(costs_ask_work *work);
void costs_ask_list(costs_ask_work *work);
void costs_ask_rate_back(costs_ask_work *work);
void costs_ask_usual_back(costs_ask_work *work);
void costs_ask_vat_back(costs_ask_work *work);
uint32_t costs_ask_newest_income(const costs_book *book);

uint32_t costs_ask_rate_effect(costs_ask_work *work, const money_costs_rate_set *said);
void costs_ask_usual_effect(costs_ask_work *work, const money_costs_usual_set *said);
void costs_ask_position_effect(costs_ask_work *work, const money_costs_position_set *said);
void costs_ask_person_effect(costs_ask_work *work, const money_costs_person_set *said);
void costs_ask_vat_effect(costs_ask_work *work, const money_costs_income_vat_set *said);

#endif
