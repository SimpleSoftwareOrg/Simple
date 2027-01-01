#ifndef SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_words/costs_words.h"

typedef struct costs_enter_night_row {
    money_costs_entry_set said;
    core_str_t event_given;
    const costs_entry *old;
    costs_source before;
    costs_source after;
    uint32_t line;
    uint8_t how;
    bool has_vat;
    bool unchanged;
    bool below;
} costs_enter_night_row;

typedef struct costs_enter_night_state {
    costs_enter_room room;
    costs_enter_night_row rows[COSTS_ASK_NIGHT_MAX];
    costs_enter_call scratch_call;
    args_reader inner_reader;
    costs_ask_in inner_input;
} costs_enter_night_state;

typedef struct costs_enter_night_call {
    costs_ask_work work;
    costs_enter_night_state *state;
    core_str_t reason;
    int32_t night;
    uint32_t count;
    uint32_t write_count;
} costs_enter_night_call;

__attribute__((warn_unused_result)) bool costs_enter_read(costs_enter_call *call);
__attribute__((warn_unused_result)) bool costs_enter_place(costs_enter_call *call);
__attribute__((warn_unused_result)) bool costs_enter_build(costs_enter_call *call);
void costs_enter_describe(costs_enter_call *call);
void costs_enter_settle(costs_enter_call *call);
__attribute__((warn_unused_result)) bool costs_enter_sure(costs_enter_call *call);
void costs_enter_put_events(costs_enter_call *call);

void costs_enter_plan_night(const costs_ask_in *input, costs_ask_plan *plan);
void costs_enter_night_describe(costs_enter_night_call *call);
void costs_enter_night_settle(costs_enter_night_call *call);

#endif
