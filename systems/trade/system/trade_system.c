#include "systems/trade/system/trade_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/tally/tally.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_status/mix_status.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/mix/mix_views/mix_views.h"

static mix_sales_state trade_mix_sales_state;
static tally_state trade_tally_state;
static declare_state trade_mix_declare_state;
static call_state trade_mix_call_state;
static mix_sold_state trade_mix_sold_state;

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
};

static const ev_subsystem trade_subsystems[] = {
    {.name = "mix", .catalog = &mix_catalog, .instances = trade_mix_instances, .instance_count = TRADE_MIX_INSTANCES},
};

static const ev_kind_ref trade_inputs[] = {
    {MIX_CLOCK_TICK, &clock_tick_entry},
};

static const ev_kind_ref trade_outlets[] = {
    {MIX_CLOCK_WAKE, &clock_wake_entry},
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
