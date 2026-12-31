#ifndef SYSTEMS_TRADE_SYSTEM_TRADE_STATES_H
#define SYSTEMS_TRADE_SYSTEM_TRADE_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"
#include "systems/trade/mix/mix_free/mix_free.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/mix/tally/tally.h"
#include "systems/trade/recipes/recipes_drained/recipes_drained.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"

typedef struct trade_states {
    mix_sales_state mix_sales;
    tally_state tally;
    declare_state mix_declare;
    call_state mix_call;
    mix_sold_state mix_sold;
    recipes_keep_state recipes_keep;
    declare_state recipes_declare;
    call_state recipes_call;
    recipes_sold_state recipes_sold;
    recipes_drained_state recipes_drained;
    supply_keep_state supply_keep;
    declare_state supply_declare;
    call_state supply_call;
    mix_backfill_state mix_backfill;
    supply_staff_state supply_staff;
    supply_nights_state supply_nights;
    mix_attend_state mix_attend;
    mix_scheme_state mix_scheme;
    mix_free_state mix_free;
} trade_states;

extern trade_states trade_memory;

#endif
