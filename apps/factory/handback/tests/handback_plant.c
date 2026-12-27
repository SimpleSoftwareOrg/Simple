#include "apps/factory/handback/tests/handback_plant.h"

#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "lib/mod/project/catalog/project_catalog.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/projects/projects_keep/projects_keep.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"
#include "systems/factory_work/system/factory_system.h"

enum { PLANT_ROOM = 32, PLANT_SCREEN = 1, PLANT_INPUTS = 16, PLANT_SYSTEMS = 4, PLANT_PROJECTS = 3, PLANT_PROJECT_BYTES = 512 };

typedef struct plant_event {
    uint64_t presses;
} plant_event;

static const ev_field plant_fields[] = {
    {.name = "presses", .scalar = EV_U64, .offset = offsetof(plant_event, presses), .count = 1}};
static const ev_entry plant_entry = {.name = "screen.planted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(plant_event), .fields = plant_fields, .field_count = 1};
static plant_event plant_payload;
static const ev_entry *plant_entries[PLANT_ROOM];
static ev_catalog plant_catalog;
static ev_fold plant_folds[PLANT_ROOM];
static ev_selector plant_selector;
static ev_module plant_module;
static ev_instance plant_instances[PLANT_ROOM];
static ev_subsystem plant_subsystems[PLANT_ROOM];
static ev_kind_ref plant_refs[PLANT_ROOM];
static ev_system plant_system;
static const ev_system *plant_systems[PLANT_SYSTEMS];
static ev_application plant_application;
static evhost_config plant_host;
static evhost_input plant_inputs[PLANT_INPUTS];

const evhost_skip_kind handback_plant_skip = {.system = FACTORY_TASK, .kind = SCREEN_UI_VIEWER + 1};

uint16_t handback_plant_kind(void) {
    return SCREEN_UI_VIEWER + 1;
}

static void fold_plant(void *state, const ev_head *head, const unsigned char *payload) {
    screen_count *count = state;
    plant_event event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    count->presses += event.presses > 0 ? 1 : 0;
}

static void make_catalog(void) {
    plant_catalog = factory_screen_catalog;
    memcpy(plant_entries, plant_catalog.entries, plant_catalog.entry_count * sizeof plant_entries[0]);
    plant_entries[plant_catalog.entry_count] = &plant_entry;
    plant_catalog.entry_count++;
    plant_catalog.entries = plant_entries;
}

static void make_module(void) {
    plant_module = screen_press_module;
    plant_selector = plant_module.selectors[0];
    memcpy(plant_folds, plant_selector.folds, plant_selector.fold_count * sizeof plant_folds[0]);
    plant_folds[plant_selector.fold_count] =
        (ev_fold){.kind = SCREEN_UI_VIEWER + 1, .least = sizeof(plant_event), .entry = &plant_entry, .fold = fold_plant};
    plant_selector.fold_count++;
    plant_selector.folds = plant_folds;
    plant_module.selectors = &plant_selector;
}

static void make_system(void) {
    plant_system = factory_system;
    memcpy(plant_subsystems, plant_system.subsystems, plant_system.subsystem_count * sizeof plant_subsystems[0]);
    memcpy(plant_instances, plant_subsystems[PLANT_SCREEN].instances,
           plant_subsystems[PLANT_SCREEN].instance_count * sizeof plant_instances[0]);
    plant_instances[0].module = &plant_module;
    plant_subsystems[PLANT_SCREEN].instances = plant_instances;
    plant_subsystems[PLANT_SCREEN].catalog = &plant_catalog;
    memcpy(plant_refs, plant_system.inputs, plant_system.input_count * sizeof plant_refs[0]);
    plant_refs[plant_system.input_count] = (ev_kind_ref){SCREEN_UI_VIEWER + 1, &plant_entry};
    plant_system.input_count++;
    plant_system.inputs = plant_refs;
    plant_system.subsystems = plant_subsystems;
}

static void make_host(void) {
    plant_application = factory_application;
    memcpy(plant_systems, plant_application.systems, plant_application.system_count * sizeof plant_systems[0]);
    plant_systems[FACTORY_TASK] = &plant_system;
    plant_application.systems = plant_systems;
    plant_host = factory_host;
    plant_host.application = &plant_application;
}

void handback_plant_make(handback_plan *plan, uint64_t presses) {
    make_catalog();
    make_module();
    make_system();
    make_host();
    *plan = handback_today;
    plant_payload.presses = presses;
    plant_inputs[0] = (evhost_input){.system = FACTORY_TASK, .kind = SCREEN_UI_VIEWER + 1, .len = sizeof plant_payload,
                                     .payload = &plant_payload};
    memcpy(plant_inputs + 1, plan->inputs, plan->input_count * sizeof plant_inputs[0]);
    plan->inputs = plant_inputs;
    plan->input_count++;
    plan->host = &plant_host;
}

static void plant_one(handback_plan *plan, const ev_entry *entry, evhost_input input) {
    plant_system = factory_system;
    memcpy(plant_refs, plant_system.inputs, plant_system.input_count * sizeof plant_refs[0]);
    plant_refs[plant_system.input_count] = (ev_kind_ref){input.kind, entry};
    plant_system.input_count++;
    plant_system.inputs = plant_refs;
    make_host();
    *plan = handback_today;
    plant_inputs[0] = input;
    memcpy(plant_inputs + 1, plan->inputs, plan->input_count * sizeof plant_inputs[0]);
    plan->inputs = plant_inputs;
    plan->input_count++;
    plan->host = &plant_host;
}

void handback_plant_guarded(handback_plan *plan) {
    static const run_patch_guarded guarded = {.run_id = 1};
    plant_one(plan, &run_patch_guarded_entry,
              (evhost_input){.system = FACTORY_TASK, .kind = RUN_PATCH_GUARDED, .len = sizeof guarded, .payload = &guarded});
}

void handback_plant_list(handback_plan *plan) {
    static const run_project_issues failed = {.step_id = 1, .project = 2, .state = RUN_LIST_FAILED, .reason = 1};
    plant_one(plan, &run_project_issues_entry,
              (evhost_input){.system = FACTORY_TASK, .kind = RUN_PROJECT_ISSUES, .len = sizeof failed, .payload = &failed});
}

static evhost_input stop_input(const evhost_input *open, bool held) {
    static _Alignas(8) unsigned char closed[PLANT_PROJECT_BYTES];
    static project_held holds = {.act = PROJECT_HOLDS, .holder = PROJECT_BY_PERSON, .runs = PROJECT_RUNS_GO_ON};
    project_set set;
    evhost_input stop = *open;
    memcpy(&set, open->payload, sizeof set);
    holds.project = set.project;
    set.version++;
    set.state = PROJECT_CLOSED;
    memcpy(closed, open->payload, open->len);
    memcpy(closed, &set, sizeof set);
    stop.payload = closed;
    if (held) stop = (evhost_input){.system = FACTORY_TASK, .kind = PROJECTS_HELD, .len = sizeof holds, .payload = &holds};
    return stop;
}

void handback_plant_stop(handback_plan *plan, bool held) {
    *plan = handback_today;
    plant_inputs[0] = plan->inputs[0];
    plant_inputs[1] = stop_input(&plan->inputs[0], held);
    memcpy(plant_inputs + 2, plan->inputs + 1, (plan->input_count - 1u) * sizeof plant_inputs[0]);
    plan->inputs = plant_inputs;
    plan->input_count++;
}

void handback_plant_lift(handback_plan *plan) {
    static project_held lifts;
    handback_plant_stop(plan, true);
    memcpy(&lifts, plant_inputs[1].payload, sizeof lifts);
    lifts.act = PROJECT_LIFTS;
    memmove(plant_inputs + 3, plant_inputs + 2, (plan->input_count - 2u) * sizeof plant_inputs[0]);
    plant_inputs[2] = plant_inputs[1];
    plant_inputs[2].payload = &lifts;
    plan->input_count++;
}

void handback_plant_reopen(handback_plan *plan) {
    static _Alignas(8) unsigned char opened[PLANT_PROJECT_BYTES];
    project_set set;
    handback_plant_stop(plan, false);
    memcpy(&set, plant_inputs[0].payload, sizeof set);
    set.version += 2;
    memcpy(opened, plant_inputs[0].payload, plant_inputs[0].len);
    memcpy(opened, &set, sizeof set);
    memmove(plant_inputs + 3, plant_inputs + 2, (plan->input_count - 2u) * sizeof plant_inputs[0]);
    plant_inputs[2] = plant_inputs[0];
    plant_inputs[2].payload = opened;
    plan->input_count++;
}

static void fold_nothing(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

void handback_plant_before(handback_plan *plan) {
    plant_system = factory_system;
    memcpy(plant_subsystems, plant_system.subsystems, plant_system.subsystem_count * sizeof plant_subsystems[0]);
    plant_instances[0] = plant_subsystems[PLANT_PROJECTS].instances[0];
    plant_module = projects_keep_module;
    plant_selector = plant_module.selectors[0];
    memcpy(plant_folds, plant_selector.folds, plant_selector.fold_count * sizeof plant_folds[0]);
    for (uint16_t row = 0; row < plant_selector.fold_count; row++) plant_folds[row].fold = fold_nothing;
    plant_selector.folds = plant_folds;
    plant_module.selectors = &plant_selector;
    plant_instances[0].module = &plant_module;
    plant_subsystems[PLANT_PROJECTS].instances = plant_instances;
    plant_subsystems[PLANT_PROJECTS].instance_count = 1;
    plant_system.subsystems = plant_subsystems;
    make_host();
    *plan = handback_today;
    plan->host = &plant_host;
}

void handback_plant_bookless(handback_plan *plan) {
    handback_plant_before(plan);
    plant_selector.name = "projects.before";
}
