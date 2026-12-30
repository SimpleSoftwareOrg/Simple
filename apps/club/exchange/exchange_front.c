#include "apps/club/exchange/exchange_front.h"
#include "apps/club/exchange/exchange_press.h"

enum { FRONT_LINKED = 0 };

#include "systems/front/system/front_rows.h"

enum { EXCHANGE_SCREENS_ACTIONS = 8, EXCHANGE_SCREENS_FAMILIES = 1 };

static const declare_state exchange_declare_initial = {
    .table = {.families = front_families, .actions = front_actions, .server = &front_server,
              .endpoints = front_endpoints, .tools = front_tools, .family_count = FRONT_FAMILIES - EXCHANGE_SCREENS_FAMILIES,
              .action_count = FRONT_ACTIONS - EXCHANGE_SCREENS_ACTIONS,
              .endpoint_count = FRONT_ENDPOINTS, .tool_count = FRONT_TOOLS},
    .progress = {.own = {.system = FRONT_SYSTEM_NUMBER, .slot = FRONT_SUBSYSTEM_SLOT}}};

static const ev_instance exchange_instances[FRONT_INSTANCES] = {
    {.module = &http_module},
    {.module = &mcpserve_module, .state_bytes = sizeof(mcpserve_state), .binds = front_serve_binds,
     .bind_count = sizeof front_serve_binds / sizeof front_serve_binds[0]},
    {.module = &reply_module},
    {.module = &caller_module, .state_bytes = sizeof(caller_state)},
    {.module = &endpoints_module, .initial = &front_endpoints_initial, .state_bytes = sizeof(endpoints_state)},
    {.module = &declare_module, .initial = &exchange_declare_initial, .state_bytes = sizeof(declare_state)},
    {.module = &signin_module, .state_bytes = sizeof(signin_state)},
    {.module = &fetch_module, .state_bytes = sizeof(fetch_state)},
    {.module = &outcall_module, .initial = &front_outcall_initial, .state_bytes = sizeof(outcall_state)},
    {.module = &press_module, .initial = &exchange_press_initial, .state_bytes = sizeof(press_state),
     .binds = front_press_binds, .bind_count = FRONT_PRESS_BINDS},
};

static const ev_subsystem exchange_subsystems[] = {
    {.name = "mcp", .catalog = &mcp_catalog, .instances = exchange_instances, .instance_count = FRONT_INSTANCES},
    {.name = "notify", .catalog = &notify_catalog, .instances = front_notify_instances,
     .instance_count = FRONT_NOTIFY_INSTANCES},
};

const ev_system exchange_front = {
    .name = "front",
    .subsystems = exchange_subsystems, .subsystem_count = sizeof exchange_subsystems / sizeof exchange_subsystems[0],
    .foreign = &front_foreign,
    .shared = front_shared, .shared_count = FRONT_SHARED_INSTANCES,
    .inputs = front_inputs, .input_count = sizeof front_inputs / sizeof front_inputs[0],
    .outlets = front_outlets, .outlet_count = sizeof front_outlets / sizeof front_outlets[0],
    .step_bytes = FRONT_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS,
};
