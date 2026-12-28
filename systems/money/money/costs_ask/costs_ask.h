#ifndef SYSTEMS_MONEY_MONEY_COSTS_ASK_COSTS_ASK_H
#define SYSTEMS_MONEY_MONEY_COSTS_ASK_COSTS_ASK_H

#include <stdint.h>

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
    money_costs_usual_set usual[COSTS_LINES_CAP];
} costs_ask_plan;

void costs_ask_plan_tool(const costs_ask_in *input, costs_ask_plan *plan);

#endif
