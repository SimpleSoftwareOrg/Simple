#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "systems/factory_work/system/factory_system.h"
#include "systems/factory_work/task/task_ask/task_ask.h"

static void t_factory_system_shape(ctest_t *test) {
    const ev_subsystem *subsystem = &factory_system.subsystems[0];
    CHECK_EQ_STR(test, factory_system.name, "factory");
    CHECK_EQ_U64(test, factory_system.subsystem_count, 1);
    CHECK_EQ_STR(test, subsystem->name, "task");
    CHECK_EQ_U64(test, subsystem->instance_count, FACTORY_INSTANCES);
    CHECK_EQ_U64(test, subsystem->instances[0].state_bytes, sizeof(call_state));
    CHECK_EQ_U64(test, subsystem->instances[1].state_bytes, sizeof(declare_state));
    CHECK_EQ_U64(test, subsystem->instances[2].state_bytes, 0);
    CHECK(test, subsystem->instances[2].module == &task_ask_module);
}

CTEST_SUITE("factory_instances", {"factory_system_shape", t_factory_system_shape})
