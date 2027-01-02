#ifndef SYSTEMS_MONEY_MONEY_COSTS_ASK_SHARED_COSTS_ASK_SHARED_H
#define SYSTEMS_MONEY_MONEY_COSTS_ASK_SHARED_COSTS_ASK_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

typedef struct costs_ask_in {
    args_reader *reader;
    const costs_book *book;
    const money_venue_venue *venue;
    const money_sales_shared_sales *sales;
    money_venue_shifts_shift *shifts;
    uint32_t person;
    int32_t today;
    uint16_t tool;
} costs_ask_in;

enum { COSTS_ASK_EVENT_BYTES = 16, COSTS_ASK_NIGHT_MAX = 12, COSTS_ASK_FILL_MAX = 24 };

typedef struct costs_ask_look {
    int64_t seen;
    size_t said_bytes;
    char event[COSTS_ASK_EVENT_BYTES];
    bool stands;
    uint8_t reserved[7];
} costs_ask_look;

typedef struct costs_ask_plan {
    uint8_t outcome;
    uint16_t kind;
    uint32_t count;
    core_str_t tail;
    money_costs_line_added added;
    money_costs_line_renamed renamed;
    money_costs_position_set position;
    money_costs_rate_set rate;
    money_costs_income_vat_set income;
    money_costs_person_set person;
    money_costs_day_set day;
    money_costs_entry_set entry;
    money_costs_entry_set entries[COSTS_ASK_FILL_MAX];
    costs_ask_look look;
    money_costs_usual_set usual[COSTS_LINES_CAP];
} costs_ask_plan;

typedef struct costs_ask_work {
    const costs_ask_in *input;
    costs_ask_plan *plan;
    core_buf_t *text;
    bool confirmed;
    bool has_seen;
    bool back;
    int64_t seen;
} costs_ask_work;

__attribute__((warn_unused_result)) bool costs_ask_known(costs_ask_work *work, const char *const *names, uint8_t count);
void costs_ask_date(costs_ask_work *work, const char *name, int32_t *day);
__attribute__((warn_unused_result)) bool costs_ask_string(costs_ask_work *work, const char *name, core_str_t *value, const char *missing);
__attribute__((warn_unused_result)) bool costs_ask_flag(costs_ask_work *work, const char *name);
__attribute__((warn_unused_result)) bool costs_ask_hundredths(costs_ask_work *work, const char *name, int64_t high, int64_t *value);
__attribute__((warn_unused_result)) bool costs_ask_words(costs_ask_work *work, const char *name, uint32_t most, core_str_t *value);
void costs_ask_days(costs_ask_work *work, uint8_t *days);

void costs_ask_refuse(costs_ask_work *work, const char *words);
void costs_ask_refuse_name(costs_ask_work *work, const char *words, core_str_t name);
void costs_ask_unchanged(costs_ask_work *work);
__attribute__((warn_unused_result)) uint32_t costs_ask_line(costs_ask_work *work, const char *argument);
__attribute__((warn_unused_result)) bool costs_ask_settle(costs_ask_work *work, uint32_t current);
__attribute__((warn_unused_result)) bool costs_ask_room(costs_ask_work *work, uint32_t used, uint32_t cap, uint32_t more);
__attribute__((warn_unused_result)) uint32_t costs_ask_next(const costs_ask_work *work);

#endif
