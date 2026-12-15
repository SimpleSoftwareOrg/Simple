#include "systems/trade/system/trade_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/tally/tally.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_status/mix_status.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/mix/mix_views/mix_views.h"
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

static mix_sales_state trade_mix_sales_state;
static tally_state trade_tally_state;
static declare_state trade_mix_declare_state;
static call_state trade_mix_call_state;
static mix_sold_state trade_mix_sold_state;
static recipes_keep_state trade_recipes_keep_state;
static declare_state trade_recipes_declare_state;
static call_state trade_recipes_call_state;
static recipes_sold_state trade_recipes_sold_state;
static recipes_drained_state trade_recipes_drained_state;
static supply_keep_state trade_supply_keep_state;
static declare_state trade_supply_declare_state;
static call_state trade_supply_call_state;
static mix_backfill_state trade_mix_backfill_state;
static supply_staff_state trade_supply_staff_state;
static supply_nights_state trade_supply_nights_state;
static mix_attend_state trade_mix_attend_state;
static mix_scheme_state trade_mix_scheme_state;

static const declare_state trade_mix_declare_initial = {
    .table = {.tools = mix_rows, .tool_count = MIX_TOOLS},
    .progress = {.own = {.system = TRADE_SYSTEM_NUMBER, .slot = TRADE_MIX_SLOT}}};

static const ev_instance trade_mix_instances[TRADE_MIX_INSTANCES] = {
    {.module = &mix_sales_module, .state = &trade_mix_sales_state, .state_bytes = sizeof trade_mix_sales_state},
    {.module = &tally_module, .state = &trade_tally_state, .state_bytes = sizeof trade_tally_state},
    {.module = &mix_status_module},
    {.module = &declare_module, .state = &trade_mix_declare_state, .initial = &trade_mix_declare_initial,
     .state_bytes = sizeof trade_mix_declare_state},
    {.module = &call_5_module, .state = &trade_mix_call_state, .state_bytes = sizeof trade_mix_call_state},
    {.module = &mix_sold_module, .state = &trade_mix_sold_state, .state_bytes = sizeof trade_mix_sold_state},
    {.module = &mix_views_module},
    {.module = &mix_backfill_module, .state = &trade_mix_backfill_state, .state_bytes = sizeof trade_mix_backfill_state},
    {.module = &mix_attend_module, .state = &trade_mix_attend_state, .state_bytes = sizeof trade_mix_attend_state},
    {.module = &mix_scheme_module, .state = &trade_mix_scheme_state, .state_bytes = sizeof trade_mix_scheme_state},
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
    {.module = &recipes_keep_module, .state = &trade_recipes_keep_state, .state_bytes = sizeof trade_recipes_keep_state,
     .binds = trade_recipes_keep_binds, .bind_count = sizeof trade_recipes_keep_binds / sizeof trade_recipes_keep_binds[0]},
    {.module = &recipes_ask_module},
    {.module = &declare_module, .state = &trade_recipes_declare_state, .initial = &trade_recipes_declare_initial,
     .state_bytes = sizeof trade_recipes_declare_state},
    {.module = &call_5_module, .state = &trade_recipes_call_state, .state_bytes = sizeof trade_recipes_call_state},
    {.module = &recipes_sold_module, .state = &trade_recipes_sold_state, .state_bytes = sizeof trade_recipes_sold_state,
     .binds = trade_recipes_sold_binds, .bind_count = sizeof trade_recipes_sold_binds / sizeof trade_recipes_sold_binds[0]},
    {.module = &recipes_drained_module, .state = &trade_recipes_drained_state, .state_bytes = sizeof trade_recipes_drained_state,
     .binds = trade_recipes_drained_binds, .bind_count = sizeof trade_recipes_drained_binds / sizeof trade_recipes_drained_binds[0]},
};

static const declare_state trade_supply_declare_initial = {
    .table = {.tools = supply_rows, .tool_count = SUPPLY_TOOLS},
    .progress = {.own = {.system = TRADE_SYSTEM_NUMBER, .slot = TRADE_SUPPLY_SLOT}}};

static const ev_instance trade_supply_instances[TRADE_SUPPLY_INSTANCES] = {
    {.module = &supply_keep_module, .state = &trade_supply_keep_state, .state_bytes = sizeof trade_supply_keep_state},
    {.module = &supply_ask_module},
    {.module = &declare_module, .state = &trade_supply_declare_state, .initial = &trade_supply_declare_initial,
     .state_bytes = sizeof trade_supply_declare_state},
    {.module = &call_5_module, .state = &trade_supply_call_state, .state_bytes = sizeof trade_supply_call_state},
    {.module = &supply_staff_module, .state = &trade_supply_staff_state, .state_bytes = sizeof trade_supply_staff_state},
    {.module = &supply_nights_module, .state = &trade_supply_nights_state, .state_bytes = sizeof trade_supply_nights_state,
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

const ev_system trade_system = {
    .name = "trade",
    .subsystems = trade_subsystems,
    .subsystem_count = sizeof trade_subsystems / sizeof trade_subsystems[0],
    .foreign = &trade_foreign,
    .inputs = trade_inputs,
    .input_count = sizeof trade_inputs / sizeof trade_inputs[0],
    .outlets = trade_outlets,
    .outlet_count = sizeof trade_outlets / sizeof trade_outlets[0],
    .step_bytes = TRADE_STEP_BYTES,
    .inbox_bytes = TRADE_INBOX_BYTES,
    .inbox_inputs = TRADE_INBOX_INPUTS,
};
