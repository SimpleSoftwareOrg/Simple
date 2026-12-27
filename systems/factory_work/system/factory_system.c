#include "systems/factory_work/system/factory_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "systems/factory_work/foreign/factory_foreign.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/projects/projects_hold/projects_hold.h"
#include "systems/factory_work/projects/projects_keep/projects_keep.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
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
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"
#include "systems/factory_work/screen/screen_run/screen_run.h"
#include "systems/factory_work/shared/factory_projects/factory_projects.h"
#include "systems/factory_work/task/catalog/task_catalog.h"
#include "systems/factory_work/task/task_ask/task_ask.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

enum { FACTORY_STEP_BYTES = 3145728, FACTORY_INBOX_BYTES = 131072, FACTORY_INBOX_INPUTS = 2 };

static call_state factory_call_state;
static declare_state factory_declare_state;
static task_keep_state factory_keep_state;
static screen_press_state factory_press_state;
static run_table factory_run_table;
static run_output_state factory_run_outputs;
static run_clone_table factory_run_clones;
static run_brief_state factory_run_briefs;
static run_agent_state factory_run_agents;
static run_screen_state factory_run_screen;
static run_ledger_state factory_run_ledger;
static run_issues_state factory_run_issues;
static run_result_state factory_run_results;
static run_said_state factory_run_said;
static run_publish_state factory_run_publishes;
static run_discard_state factory_run_discards;
static run_pull_state factory_run_pulls;
static run_disk_state factory_run_disk;
static run_guard_state factory_run_guards;
static call_state factory_run_calls;
static declare_state factory_run_declares;
static run_tools_state factory_run_tools;
static projects_keep_state factory_projects_book;
static factory_projects_state factory_shared_projects;

static const declare_state factory_declare_initial = {
    .table = {.tools = task_ask_rows, .tool_count = TASK_ASK_TOOLS},
    .progress = {.own = {.system = FACTORY_SYSTEM_NUMBER, .slot = FACTORY_TASK_SLOT}},
};

static const declare_state factory_run_declare_initial = {
    .table = {.tools = run_tools_rows, .tool_count = RUN_TOOLS_COUNT},
    .progress = {.own = {.system = FACTORY_SYSTEM_NUMBER, .slot = FACTORY_RUN_SLOT}},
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
    {.module = &screen_run_module},
};

static const ev_instance factory_run_instances[FACTORY_RUN_INSTANCES] = {
    {.module = &run_keep_module, .state = &factory_run_table, .state_bytes = sizeof factory_run_table},
    {.module = &run_container_module},
    {.module = &run_output_module, .state = &factory_run_outputs, .state_bytes = sizeof factory_run_outputs},
    {.module = &run_clone_module, .state = &factory_run_clones, .state_bytes = sizeof factory_run_clones},
    {.module = &run_brief_module, .state = &factory_run_briefs, .state_bytes = sizeof factory_run_briefs},
    {.module = &run_agent_module, .state = &factory_run_agents, .state_bytes = sizeof factory_run_agents},
    {.module = &run_screen_module, .state = &factory_run_screen, .state_bytes = sizeof factory_run_screen},
    {.module = &run_ledger_module, .state = &factory_run_ledger, .state_bytes = sizeof factory_run_ledger},
    {.module = &run_issues_module, .state = &factory_run_issues, .state_bytes = sizeof factory_run_issues},
    {.module = &run_order_module},
    {.module = &run_result_module, .state = &factory_run_results, .state_bytes = sizeof factory_run_results},
    {.module = &run_said_module, .state = &factory_run_said, .state_bytes = sizeof factory_run_said},
    {.module = &run_publish_module, .state = &factory_run_publishes, .state_bytes = sizeof factory_run_publishes},
    {.module = &run_discard_module, .state = &factory_run_discards, .state_bytes = sizeof factory_run_discards},
    {.module = &run_pull_module, .state = &factory_run_pulls, .state_bytes = sizeof factory_run_pulls},
    {.module = &run_disk_module, .state = &factory_run_disk, .state_bytes = sizeof factory_run_disk},
    {.module = &call_module, .state = &factory_run_calls, .state_bytes = sizeof factory_run_calls},
    {.module = &declare_module,
     .state = &factory_run_declares,
     .initial = &factory_run_declare_initial,
     .state_bytes = sizeof factory_run_declares},
    {.module = &run_tools_module, .state = &factory_run_tools, .state_bytes = sizeof factory_run_tools},
    {.module = &run_guard_module, .state = &factory_run_guards, .state_bytes = sizeof factory_run_guards},
};

static const ev_instance factory_projects_instances[FACTORY_PROJECTS_INSTANCES] = {
    {.module = &projects_keep_module, .state = &factory_projects_book, .state_bytes = sizeof factory_projects_book},
    {.module = &projects_hold_module},
};

static const ev_instance factory_shared[FACTORY_SHARED_INSTANCES] = {
    {.module = &factory_projects_module, .state = &factory_shared_projects, .state_bytes = sizeof factory_shared_projects},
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
    {.name = "run",
     .catalog = &factory_run_catalog,
     .instances = factory_run_instances,
     .instance_count = FACTORY_RUN_INSTANCES},
    {.name = "projects",
     .catalog = &factory_projects_catalog,
     .instances = factory_projects_instances,
     .instance_count = FACTORY_PROJECTS_INSTANCES},
};

static const ev_kind_ref factory_inputs[] = {
    {TASK_CLOCK_TICK, &clock_tick_entry},
    {SCREEN_UI_OPENED, &ui_opened_entry},
    {SCREEN_UI_ACTION, &ui_action_entry},
    {SCREEN_UI_CLOSED, &ui_closed_entry},
    {SCREEN_UI_VIEWER, &ui_viewer_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_IO_BLOB_STORED, &io_blob_stored_entry},
    {RUN_LIMIT, &run_limit_entry},
    {RUN_DISK_WATCH, &run_disk_watch_entry},
    {PROJECTS_SET, &project_set_entry},
    {PROJECTS_HELD, &project_held_entry},
};
static const ev_kind_ref factory_outlets[] = {
    {TASK_CLOCK_WAKE, &clock_wake_entry},
    {RUN_CLOCK_WAKE, &clock_wake_entry},
    {RUN_PROC_START_WANTED, &proc_start_wanted_entry},
    {RUN_PROC_KILL_WANTED, &proc_kill_wanted_entry},
    {RUN_IO_BLOB_PART, &io_blob_part_entry},
    {RUN_IO_BLOB_CLOSE, &io_blob_close_entry},
};

const ev_system factory_system = {
    .name = "factory",
    .subsystems = factory_subsystems,
    .subsystem_count = sizeof factory_subsystems / sizeof factory_subsystems[0],
    .shared = factory_shared,
    .shared_count = FACTORY_SHARED_INSTANCES,
    .foreign = &factory_foreign,
    .inputs = factory_inputs,
    .input_count = sizeof factory_inputs / sizeof factory_inputs[0],
    .outlets = factory_outlets,
    .outlet_count = sizeof factory_outlets / sizeof factory_outlets[0],
    .step_bytes = FACTORY_STEP_BYTES,
    .inbox_bytes = FACTORY_INBOX_BYTES,
    .inbox_inputs = FACTORY_INBOX_INPUTS,
};
