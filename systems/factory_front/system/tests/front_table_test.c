#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/view/declare/declare.h"
#include "systems/factory_front/system/factory_front_table.h"
#include "systems/factory_front/system/front_system.h"

static void t_table_is_well_formed(ctest_t *test) {
    CHECK_EQ_U64(test, declare_table_check(&factory_front_table), DECLARE_FINE);
    CHECK_EQ_U64(test, factory_front_table.family_count, 1);
    CHECK_EQ_U64(test, factory_front_table.action_count, 17);
    CHECK_EQ_STR(test, factory_front_table.actions[15].tool, "factory_hold");
    CHECK_EQ_STR(test, factory_front_table.actions[16].tool, "factory_open");
    CHECK_EQ_STR(test, factory_front_table.actions[14].name, "again");
    CHECK_EQ_STR(test, factory_front_table.actions[14].tool, "factory_again");
    CHECK_EQ_STR(test, factory_front_table.actions[13].name, "disk");
    CHECK_EQ_STR(test, factory_front_table.actions[13].tool, "factory_disk");
    CHECK_EQ_STR(test, factory_front_table.actions[1].name, "add");
    CHECK_EQ_STR(test, factory_front_table.actions[1].tool, "factory_add");
    CHECK_EQ_U64(test, factory_front_table.endpoint_count, 1);
    CHECK_EQ_STR(test, factory_front_table.server->name, "factory");
    CHECK_EQ_STR(test, factory_front_table.actions[0].family, "factory");
    CHECK_EQ_STR(test, factory_front_table.actions[0].name, "status");
    CHECK_EQ_STR(test, factory_front_table.actions[0].tool, "factory_status");
    CHECK_EQ_STR(test, factory_front_table.endpoints[0].path, "/mcp");
    CHECK_EQ_U64(test, factory_front_table.endpoints[0].verbs, 1u << (HTTPROUTE_POST - 1));
    CHECK_EQ_U64(test, factory_front_table.endpoints[0].serve, 1);
}

static void t_system_shape(ctest_t *test) {
    CHECK_EQ_STR(test, factory_front_system.name, "factory_front");
    CHECK_EQ_U64(test, factory_front_system.subsystem_count, 1);
    CHECK_EQ_U64(test, factory_front_system.subsystems[0].instance_count, FACTORY_FRONT_INSTANCES);
}

CTEST_SUITE("factory_front_table",
            {"table_is_well_formed", t_table_is_well_formed},
            {"system_shape", t_system_shape})
