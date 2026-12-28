#ifndef SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_night/costs_night.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { COSTS_ENTER_PLACES = 64, COSTS_ENTER_DIGITS = 8 };

typedef struct costs_enter_room {
    costs_picked picked;
    costs_night_scratch night;
    costs_night_place places[COSTS_ENTER_PLACES];
} costs_enter_room;

typedef struct costs_enter_stands {
    costs_source source;
    bool gone_left_out;
} costs_enter_stands;

typedef struct costs_enter_call {
    costs_ask_work work;
    costs_enter_room *room;
    const costs_entry *old;
    money_costs_entry_set said;
    core_str_t reason;
    core_str_t event_given;
    int32_t moved_from;
    uint32_t line;
    uint8_t how;
    bool moved;
    bool has_amount;
} costs_enter_call;

bool costs_enter_read(costs_enter_call *call);

bool costs_enter_place(costs_enter_call *call);
bool costs_enter_named(costs_enter_call *call, int32_t night, const costs_entry **entry);

bool costs_enter_build(costs_enter_call *call);

void costs_enter_describe(costs_enter_call *call);
void costs_enter_settle(costs_enter_call *call);
void costs_enter_refused(costs_enter_call *call, uint8_t why);
void costs_enter_entry_name(core_buf_t *text, uint32_t fact);
void costs_enter_amount(core_buf_t *text, int64_t cents);

#endif
