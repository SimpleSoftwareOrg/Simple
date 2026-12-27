#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "systems/factory_work/projects/projects_hold/projects_hold.h"
#include "systems/factory_work/projects/projects_keep/projects_keep.h"
#include "systems/factory_work/run/run_agent/run_agent.h"
#include "systems/factory_work/run/run_brief/run_brief.h"
#include "systems/factory_work/run/run_clone/run_clone.h"
#include "systems/factory_work/run/run_container/run_container.h"
#include "systems/factory_work/run/run_discard/run_discard.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_guard/run_guard.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_order/run_order.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/run_publish/run_publish.h"
#include "systems/factory_work/run/run_pull/run_pull.h"
#include "systems/factory_work/run/run_result/run_result.h"
#include "systems/factory_work/run/run_said/run_said.h"
#include "systems/factory_work/run/run_screen/run_screen.h"
#include "systems/factory_work/run/run_tools/run_tools.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"
#include "systems/factory_work/screen/screen_run/screen_run.h"
#include "systems/factory_work/shared/factory_projects/factory_projects.h"
#include "systems/factory_work/system/factory_system.h"
#include "systems/factory_work/task/task_ask/task_ask.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

static void t_factory_system_shape(ctest_t *test) {
    const ev_subsystem *subsystem = &factory_system.subsystems[0];
    CHECK_EQ_STR(test, factory_system.name, "factory");
    CHECK_EQ_U64(test, factory_system.subsystem_count, 4);
    CHECK_EQ_STR(test, factory_system.subsystems[1].name, "screen");
    CHECK_EQ_U64(test, factory_system.subsystems[1].instance_count, 2u);
    CHECK(test, factory_system.subsystems[1].instances[0].module == &screen_press_module);
    CHECK(test, factory_system.subsystems[1].instances[1].module == &screen_run_module);
    CHECK_EQ_STR(test, subsystem->name, "task");
    CHECK_EQ_U64(test, subsystem->instance_count, FACTORY_INSTANCES);
    CHECK_EQ_U64(test, subsystem->instances[0].state_bytes, sizeof(call_state));
    CHECK_EQ_U64(test, subsystem->instances[1].state_bytes, sizeof(declare_state));
    CHECK_EQ_U64(test, subsystem->instances[2].state_bytes, 0);
    CHECK(test, subsystem->instances[2].module == &task_ask_module);
    CHECK_EQ_U64(test, subsystem->instances[3].state_bytes, sizeof(task_keep_state));
    CHECK(test, subsystem->instances[3].module == &task_keep_module);
}

static const ev_module *const run_modules[] = {
    &run_keep_module, &run_container_module, &run_output_module, &run_clone_module, &run_brief_module, &run_agent_module,
    &run_screen_module, &run_ledger_module, &run_issues_module, &run_order_module,
    &run_result_module, &run_said_module, &run_publish_module, &run_discard_module, &run_pull_module,
    &run_disk_module, &call_module, &declare_module, &run_tools_module, &run_guard_module};

static void t_the_run_subsystem_has_its_modules_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &factory_system.subsystems[2];
    CHECK_EQ_STR(test, subsystem->name, "run");
    CHECK_EQ_U64(test, subsystem->instance_count, sizeof run_modules / sizeof run_modules[0]);
    for (uint32_t index = 0; index < sizeof run_modules / sizeof run_modules[0]; index++) {
        CHECK(test, subsystem->instances[index].module == run_modules[index]);
    }
}

static void t_the_projects_subsystem_keeps_the_book(ctest_t *test) {
    const ev_subsystem *subsystem = &factory_system.subsystems[3];
    CHECK_EQ_STR(test, subsystem->name, "projects");
    CHECK_EQ_U64(test, subsystem->instance_count, 2);
    CHECK(test, subsystem->instances[0].module == &projects_keep_module);
    CHECK(test, subsystem->instances[1].module == &projects_hold_module);
    CHECK_EQ_U64(test, factory_system.shared_count, 1);
    CHECK(test, factory_system.shared[0].module == &factory_projects_module);
}

CTEST_SUITE("factory_instances",
            {"factory_system_shape", t_factory_system_shape},
            {"the_run_subsystem_has_its_modules_in_order", t_the_run_subsystem_has_its_modules_in_order},
            {"the_projects_subsystem_keeps_the_book", t_the_projects_subsystem_keeps_the_book})
