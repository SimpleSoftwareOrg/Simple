#include "systems/factory_work/system/factory_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "systems/factory_work/foreign/factory_foreign.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"
#include "systems/factory_work/task/catalog/task_catalog.h"
#include "systems/factory_work/task/task_ask/task_ask.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

enum { FACTORY_STEP_BYTES = 524288, FACTORY_INBOX_BYTES = 131072, FACTORY_INBOX_INPUTS = 2 };

static call_state factory_call_state;
static declare_state factory_declare_state;
static task_keep_state factory_keep_state;
static screen_press_state factory_press_state;

static const declare_state factory_declare_initial = {
    .table = {.tools = task_ask_rows, .tool_count = TASK_ASK_TOOLS},
    .progress = {.own = {.system = FACTORY_SYSTEM_NUMBER, .slot = FACTORY_TASK_SLOT}},
};

static const ev_instance factory_instances[FACTORY_INSTANCES] = {
    {.module = &call_module, .state = &factory_call_state, .state_bytes = sizeof factory_call_state},
    {.module = &declare_module,
     .state = &factory_declare_state,
     .initial = &factory_declare_initial,
     .state_bytes = sizeof factory_declare_state},
    {.module = &task_ask_module},
    {.module = &task_keep_module, .state = &factory_keep_state, .state_bytes = sizeof factory_keep_state},
};

static const ev_instance factory_screen_instances[FACTORY_SCREEN_INSTANCES] = {
    {.module = &screen_press_module, .state = &factory_press_state, .state_bytes = sizeof factory_press_state},
};

static const ev_subsystem factory_subsystems[] = {
    {.name = "task",
     .catalog = &factory_task_catalog,
     .instances = factory_instances,
     .instance_count = FACTORY_INSTANCES},
    {.name = "screen",
     .catalog = &factory_screen_catalog,
     .instances = factory_screen_instances,
     .instance_count = FACTORY_SCREEN_INSTANCES},
};

static const ev_kind_ref factory_inputs[] = {
    {TASK_CLOCK_TICK, &clock_tick_entry},
    {SCREEN_UI_OPENED, &ui_opened_entry},
    {SCREEN_UI_ACTION, &ui_action_entry},
    {SCREEN_UI_CLOSED, &ui_closed_entry},
};
static const ev_kind_ref factory_outlets[] = {{TASK_CLOCK_WAKE, &clock_wake_entry}};

const ev_system factory_system = {
    .name = "factory",
    .subsystems = factory_subsystems,
    .subsystem_count = sizeof factory_subsystems / sizeof factory_subsystems[0],
    .foreign = &factory_foreign,
    .inputs = factory_inputs,
    .input_count = sizeof factory_inputs / sizeof factory_inputs[0],
    .outlets = factory_outlets,
    .outlet_count = sizeof factory_outlets / sizeof factory_outlets[0],
    .step_bytes = FACTORY_STEP_BYTES,
    .inbox_bytes = FACTORY_INBOX_BYTES,
    .inbox_inputs = FACTORY_INBOX_INPUTS,
};
