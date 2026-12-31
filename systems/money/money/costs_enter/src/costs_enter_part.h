#ifndef SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_ENTER_SRC_COSTS_ENTER_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_night/costs_night.h"
#include "systems/money/money/costs_words/costs_words.h"

enum {
    COSTS_ENTER_PLACES = UINT8_MAX + 1,
    COSTS_ENTER_DIGITS = 8,
    COSTS_ENTER_CHOICES = 16,
    COSTS_ENTER_FACTS_IN_SEEN = 2
};

typedef struct costs_enter_rate_search {
    costs_rate_answer rate;
    uint32_t met;
    bool two;
    bool two_vat;
} costs_enter_rate_search;

typedef struct costs_enter_fitting {
    uint8_t live[MONEY_COSTS_ID_BYTES];
    uint8_t cancelled[MONEY_COSTS_ID_BYTES];
    uint32_t n_live;
    uint32_t n_cancelled;
} costs_enter_fitting;

typedef struct costs_enter_found {
    const costs_entry *found;
    uint32_t count;
} costs_enter_found;

typedef struct costs_enter_room {
    costs_picked picked;
    costs_night_scratch night;
    costs_night_place places[COSTS_ENTER_PLACES];
    costs_night_event met;
} costs_enter_room;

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
__attribute__((warn_unused_result)) bool costs_enter_read_paid(costs_enter_call *call);

__attribute__((warn_unused_result)) bool costs_enter_place(costs_enter_call *call);
void costs_enter_digits(core_buf_t *text, const uint8_t event[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) bool costs_enter_digits_are(const uint8_t event[MONEY_COSTS_ID_BYTES], core_str_t given);
void costs_enter_offer(costs_enter_call *call, uint32_t before, const uint8_t event[MONEY_COSTS_ID_BYTES]);
void costs_enter_put_left(costs_enter_call *call, uint32_t offered);
__attribute__((warn_unused_result)) bool costs_enter_next_event(costs_enter_call *call, int32_t night, costs_night_cursor *cursor);
__attribute__((warn_unused_result)) size_t costs_enter_places(costs_enter_call *call, const costs_place *place);
void costs_enter_choice(costs_enter_call *call, const uint8_t event[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) costs_enter_found costs_enter_search(costs_enter_call *call, int32_t night);
__attribute__((warn_unused_result)) costs_enter_fitting costs_enter_events_that_fit(costs_enter_call *call);
__attribute__((warn_unused_result)) uint32_t costs_enter_holder_there(const costs_enter_call *call);

__attribute__((warn_unused_result)) bool costs_enter_build(costs_enter_call *call);
__attribute__((warn_unused_result)) costs_enter_rate_search costs_enter_rate_of_night(costs_enter_call *call);
__attribute__((warn_unused_result)) bool costs_enter_same_figures(const money_costs_entry_set *old, const money_costs_entry_set *said);

void costs_enter_describe(costs_enter_call *call);
__attribute__((warn_unused_result)) costs_source costs_enter_source_at(costs_enter_call *call, int32_t night, uint8_t part, uint32_t without);
__attribute__((warn_unused_result)) bool costs_enter_gone_on(const costs_enter_call *call);
__attribute__((warn_unused_result)) const char *costs_enter_unknown_words(uint8_t why);
__attribute__((warn_unused_result)) const char *costs_enter_from_words(uint8_t from);
__attribute__((warn_unused_result)) int64_t costs_enter_counted_cents(const costs_source *source);
void costs_enter_settle(costs_enter_call *call);
__attribute__((warn_unused_result)) bool costs_enter_sure(costs_enter_call *call);
void costs_enter_put_events(costs_enter_call *call);
void costs_enter_refused(costs_enter_call *call, uint8_t why);
__attribute__((warn_unused_result)) const char *costs_enter_why_words(uint8_t why);
void costs_enter_entry_name(core_buf_t *text, uint32_t fact);
void costs_enter_amount(core_buf_t *text, int64_t cents);

void costs_enter_plan_night(const costs_ask_in *input, costs_ask_plan *plan);
void costs_enter_night_describe(costs_enter_night_call *call);
void costs_enter_night_settle(costs_enter_night_call *call);

#endif
