#ifndef SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_night/costs_night.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { COSTS_ENTER_PLACES = UINT8_MAX + 1, COSTS_ENTER_DIGITS = 8, COSTS_ENTER_CHOICES = 16 };

typedef struct costs_enter_room {
    costs_picked picked;
    costs_night_scratch night;
    costs_night_place places[COSTS_ENTER_PLACES];
    costs_night_event met;
} costs_enter_room;

typedef struct costs_enter_call {
    costs_ask_work work;
    costs_enter_room *room;
    const costs_entry *old;
    money_costs_entry_set said;
    core_str_t reason;
    core_str_t event_given;
    core_str_t moved_event;
    int32_t night;
    int32_t moved_from;
    uint32_t line;
    uint8_t how;
    bool moved;
    bool has_amount;
    bool at_source;
} costs_enter_call;

__attribute__((warn_unused_result)) bool costs_enter_read(costs_enter_call *call);

__attribute__((warn_unused_result)) bool costs_enter_place(costs_enter_call *call);
void costs_enter_digits(core_buf_t *text, const uint8_t event[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) bool costs_enter_digits_are(const uint8_t event[MONEY_COSTS_ID_BYTES], core_str_t given);
void costs_enter_offer(costs_enter_call *call, uint32_t before, const uint8_t event[MONEY_COSTS_ID_BYTES]);
void costs_enter_put_left(costs_enter_call *call, uint32_t offered);
__attribute__((warn_unused_result)) bool costs_enter_next_event(costs_enter_call *call, int32_t night, costs_night_cursor *cursor);
__attribute__((warn_unused_result)) size_t costs_enter_places(costs_enter_call *call, const costs_place *place);
void costs_enter_choice(costs_enter_call *call, const uint8_t event[MONEY_COSTS_ID_BYTES]);

__attribute__((warn_unused_result)) bool costs_enter_build(costs_enter_call *call);

void costs_enter_describe(costs_enter_call *call);
void costs_enter_settle(costs_enter_call *call);
__attribute__((warn_unused_result)) bool costs_enter_sure(costs_enter_call *call);
void costs_enter_put_events(costs_enter_call *call);
void costs_enter_refused(costs_enter_call *call, uint8_t why);
void costs_enter_entry_name(core_buf_t *text, uint32_t fact);
void costs_enter_amount(core_buf_t *text, int64_t cents);

#endif
