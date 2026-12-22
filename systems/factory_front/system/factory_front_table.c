#include "systems/factory_front/system/factory_front_table.h"

#include "lib/fmt/httproute/httproute.h"

const declare_server factory_front_server = {
    .name = "factory",
    .version = "0.1.0",
    .instructions = "Factory server. Call the factory family with action status to list tasks, or action add "
                    "with an issue number and a title to add one.",
    .has_directory = 1,
};

const declare_family factory_front_families[FACTORY_FRONT_FAMILIES] = {
    {.name = "factory",
     .title = "Factory",
     .summary = "List the factory's tasks and add new ones.",
     .order = 0},
};

const declare_action factory_front_actions[FACTORY_FRONT_ACTIONS] = {
    {.family = "factory",
     .name = "status",
     .summary = "Lists the factory's tasks: task number, issue and title.",
     .tool = "factory_status"},
    {.family = "factory",
     .name = "add",
     .summary = "Adds a task for a JUI issue (issue number and title).",
     .tool = "factory_add"},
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
