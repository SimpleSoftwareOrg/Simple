#ifndef SYSTEMS_TRADE_SYSTEM_TRADE_ROWS_H
#define SYSTEMS_TRADE_SYSTEM_TRADE_ROWS_H

#include <stddef.h>

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"
#include "systems/trade/mix/mix_free/mix_free.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/mix/mix_status/mix_status.h"
#include "systems/trade/mix/mix_views/mix_views.h"
#include "systems/trade/mix/tally/tally.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"
#include "systems/trade/recipes/recipes_drained/recipes_drained.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"
#include "systems/trade/supply/catalog/supply_catalog.h"
#include "systems/trade/supply/supply_ask/supply_ask.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"
#include "systems/trade/supply/supply_report/supply_report.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"
#include "systems/trade/system/trade_states.h"
#include "systems/trade/system/trade_system.h"

static const declare_state trade_mix_declare_initial = {
    .table = {.tools = mix_rows, .tool_count = MIX_TOOLS},
    .progress = {.own = {.system = TRADE_SYSTEM_NUMBER, .slot = TRADE_MIX_SLOT}}};

static const ev_instance trade_mix_instances[TRADE_MIX_INSTANCES] = {
    {.module = &mix_sales_module, .state = TRADE_LINKED ? &trade_memory.mix_sales : NULL, .state_bytes = sizeof(mix_sales_state)},
    {.module = &tally_module, .state = TRADE_LINKED ? &trade_memory.tally : NULL, .state_bytes = sizeof(tally_state)},
    {.module = &mix_status_module},
    {.module = &declare_module, .state = TRADE_LINKED ? &trade_memory.mix_declare : NULL, .initial = &trade_mix_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &call_5_module, .state = TRADE_LINKED ? &trade_memory.mix_call : NULL, .state_bytes = sizeof(call_state)},
    {.module = &mix_sold_module, .state = TRADE_LINKED ? &trade_memory.mix_sold : NULL, .state_bytes = sizeof(mix_sold_state)},
    {.module = &mix_views_module},
    {.module = &mix_backfill_module, .state = TRADE_LINKED ? &trade_memory.mix_backfill : NULL, .state_bytes = sizeof(mix_backfill_state)},
    {.module = &mix_attend_module, .state = TRADE_LINKED ? &trade_memory.mix_attend : NULL, .state_bytes = sizeof(mix_attend_state)},
    {.module = &mix_scheme_module, .state = TRADE_LINKED ? &trade_memory.mix_scheme : NULL, .state_bytes = sizeof(mix_scheme_state)},
    {.module = &mix_free_module, .state = TRADE_LINKED ? &trade_memory.mix_free : NULL, .state_bytes = sizeof(mix_free_state)},
};

static const declare_state trade_recipes_declare_initial = {
    .table = {.tools = recipes_rows, .tool_count = RECIPES_TOOLS},
    .progress = {.own = {.system = TRADE_SYSTEM_NUMBER, .slot = TRADE_RECIPES_SLOT}}};

static const ev_bind trade_recipes_sold_binds[] = {{RECIPES_SOLD_BIND_NIGHT_SOLD, MIX_NIGHT_SOLD}};
static const ev_bind trade_recipes_drained_binds[] = {{RECIPES_DRAINED_BIND_NIGHT_SOLD, MIX_NIGHT_SOLD},
                                                      {RECIPES_DRAINED_BIND_ARTICLE, SUPPLY_ARTICLE_SET}};
static const ev_bind trade_recipes_keep_binds[] = {{RECIPES_KEEP_BIND_ARTICLE, SUPPLY_ARTICLE_SET}};
static const ev_bind trade_supply_nights_binds[] = {{SUPPLY_NIGHTS_BIND_DRAINED, RECIPES_NIGHT_DRAINED}};

static const ev_instance trade_recipes_instances[TRADE_RECIPES_INSTANCES] = {
    {.module = &recipes_keep_module, .state = TRADE_LINKED ? &trade_memory.recipes_keep : NULL, .state_bytes = sizeof(recipes_keep_state),
     .binds = trade_recipes_keep_binds, .bind_count = sizeof trade_recipes_keep_binds / sizeof trade_recipes_keep_binds[0]},
    {.module = &recipes_ask_module},
    {.module = &declare_module, .state = TRADE_LINKED ? &trade_memory.recipes_declare : NULL, .initial = &trade_recipes_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &call_5_module, .state = TRADE_LINKED ? &trade_memory.recipes_call : NULL, .state_bytes = sizeof(call_state)},
    {.module = &recipes_sold_module, .state = TRADE_LINKED ? &trade_memory.recipes_sold : NULL, .state_bytes = sizeof(recipes_sold_state),
     .binds = trade_recipes_sold_binds, .bind_count = sizeof trade_recipes_sold_binds / sizeof trade_recipes_sold_binds[0]},
    {.module = &recipes_drained_module, .state = TRADE_LINKED ? &trade_memory.recipes_drained : NULL, .state_bytes = sizeof(recipes_drained_state),
     .binds = trade_recipes_drained_binds, .bind_count = sizeof trade_recipes_drained_binds / sizeof trade_recipes_drained_binds[0]},
};

static const declare_state trade_supply_declare_initial = {
    .table = {.tools = supply_rows, .tool_count = SUPPLY_TOOLS},
    .progress = {.own = {.system = TRADE_SYSTEM_NUMBER, .slot = TRADE_SUPPLY_SLOT}}};

static const ev_instance trade_supply_instances[TRADE_SUPPLY_INSTANCES] = {
    {.module = &supply_keep_module, .state = TRADE_LINKED ? &trade_memory.supply_keep : NULL, .state_bytes = sizeof(supply_keep_state)},
    {.module = &supply_ask_module},
    {.module = &declare_module, .state = TRADE_LINKED ? &trade_memory.supply_declare : NULL, .initial = &trade_supply_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &call_5_module, .state = TRADE_LINKED ? &trade_memory.supply_call : NULL, .state_bytes = sizeof(call_state)},
    {.module = &supply_staff_module, .state = TRADE_LINKED ? &trade_memory.supply_staff : NULL, .state_bytes = sizeof(supply_staff_state)},
    {.module = &supply_nights_module, .state = TRADE_LINKED ? &trade_memory.supply_nights : NULL, .state_bytes = sizeof(supply_nights_state),
     .binds = trade_supply_nights_binds, .bind_count = sizeof trade_supply_nights_binds / sizeof trade_supply_nights_binds[0]},
    {.module = &supply_report_module},
};

static const ev_subsystem trade_subsystems[] = {
    {.name = "mix", .catalog = &mix_catalog, .instances = trade_mix_instances, .instance_count = TRADE_MIX_INSTANCES},
    {.name = "recipes", .catalog = &recipes_catalog, .instances = trade_recipes_instances, .instance_count = TRADE_RECIPES_INSTANCES},
    {.name = "supply", .catalog = &supply_catalog, .instances = trade_supply_instances, .instance_count = TRADE_SUPPLY_INSTANCES},
};

static const ev_kind_ref trade_inputs[] = {
    {MIX_CLOCK_TICK, &clock_tick_entry},
    {RECIPES_CLOCK_TICK, &clock_tick_entry},
    {SUPPLY_CLOCK_TICK, &clock_tick_entry},
};

static const ev_kind_ref trade_outlets[] = {
    {MIX_CLOCK_WAKE, &clock_wake_entry},
    {RECIPES_CLOCK_WAKE, &clock_wake_entry},
    {SUPPLY_CLOCK_WAKE, &clock_wake_entry},
};

#endif
