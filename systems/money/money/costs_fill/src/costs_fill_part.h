#ifndef SYSTEMS_MONEY_MONEY_COSTS_FILL_SRC_COSTS_FILL_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_FILL_SRC_COSTS_FILL_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { COSTS_FILL_PEOPLE_MAX = 9, COSTS_FILL_WEEK = 7 };

typedef struct costs_fill_rate {
    int64_t amount;
    int32_t since_day;
    uint32_t fact;
    uint16_t vat;
    uint8_t paid;
    uint8_t kind;
    bool estimated;
} costs_fill_rate;

typedef struct costs_fill_row {
    money_costs_entry_set said;
    const costs_entry *old;
    uint32_t line;
    int32_t day;
    int32_t nearest_day;
    uint8_t how;
    bool has_amount;
    bool has_number;
    bool rate_nearest;
    bool unchanged;
    bool grouped;
} costs_fill_row;

typedef struct costs_fill_gap_room {
    costs_month_scratch scratch;
    costs_gaps gaps;
} costs_fill_gap_room;

typedef struct costs_fill_state {
    union {
        costs_enter_room enter;
        costs_fill_gap_room gap;
    } work;
    costs_fill_row rows[COSTS_ASK_FILL_MAX];
    costs_enter_call scratch_call;
    args_reader inner_reader;
    costs_ask_in inner_input;
} costs_fill_state;

typedef struct costs_fill_call {
    costs_ask_work work;
    costs_fill_state *state;
    core_str_t reason;
    int32_t first;
    int32_t last;
    uint32_t count;
    uint32_t write_count;
} costs_fill_call;

typedef struct costs_fill_gap_item {
    int64_t amount;
    uint32_t number;
    uint8_t place;
    bool has_number;
    bool has_amount;
    uint8_t reserved;
} costs_fill_gap_item;

typedef struct costs_fill_gap_answer {
    core_str_t key;
    costs_fill_gap_item items[COSTS_GAP_LINES_MAX];
    uint32_t item_count;
    bool has_usual;
    bool usual_val;
    bool has_answers;
    uint8_t reserved;
} costs_fill_gap_answer;

void costs_fill_refuse_row(costs_fill_call *call, uint32_t index, uint32_t line, const char *words);
__attribute__((warn_unused_result)) bool costs_fill_read_month(costs_fill_call *call);
__attribute__((warn_unused_result)) bool costs_fill_read_common(costs_fill_call *call);
void costs_fill_finish(costs_fill_call *call);

__attribute__((warn_unused_result)) bool costs_fill_read_rows(costs_fill_call *call);
__attribute__((warn_unused_result)) bool costs_fill_settle_rows(costs_fill_call *call);
__attribute__((warn_unused_result)) bool costs_fill_resolve_figures(costs_fill_call *call, uint32_t index, costs_enter_call *sub);

__attribute__((warn_unused_result)) bool costs_fill_read_gap(costs_fill_call *call, costs_fill_gap_answer *answer);
__attribute__((warn_unused_result)) bool costs_fill_expand_gap(costs_fill_call *call, const costs_fill_gap_answer *answer);

void costs_fill_describe(costs_fill_call *call);
void costs_fill_settle(costs_fill_call *call);

#endif
