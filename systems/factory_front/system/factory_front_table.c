#include "systems/factory_front/system/factory_front_table.h"

#include "lib/fmt/httproute/httproute.h"

const declare_server factory_front_server = {
    .name = "factory",
    .version = "0.1.0",
    .instructions = "Factory server. Call the factory family with action status.",
    .has_directory = 1,
};

const declare_family factory_front_families[FACTORY_FRONT_FAMILIES] = {
    {.name = "factory",
     .title = "Factory",
     .summary = "Report that the factory holds no tasks yet (part one: fixed text).",
     .order = 0},
};

const declare_action factory_front_actions[FACTORY_FRONT_ACTIONS] = {
    {.family = "factory",
     .name = "status",
     .summary = "Answers that the factory holds no tasks yet (part one: fixed text).",
     .tool = "factory_status"},
};

const declare_endpoint factory_front_endpoints[FACTORY_FRONT_ENDPOINTS] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};

const declare_table factory_front_table = {
    .families = factory_front_families,
    .actions = factory_front_actions,
    .server = &factory_front_server,
    .endpoints = factory_front_endpoints,
    .family_count = FACTORY_FRONT_FAMILIES,
    .action_count = FACTORY_FRONT_ACTIONS,
    .endpoint_count = FACTORY_FRONT_ENDPOINTS,
};
