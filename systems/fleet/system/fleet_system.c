#include "systems/fleet/system/fleet_system.h"

#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/mod/nodework/nodebook/nodebook.h"
#include "lib/mod/nodework/nodeplace/nodeplace.h"
#include "systems/fleet/work/catalog/work_catalog.h"

static nodebook_state fleet_book_state;
static nodeplace_state fleet_place_state;
static const nodeplace_state fleet_place_initial = {.setup = {.rule = NODEPLACE_FIRST_FIT, .cluster = FLEET_CLUSTER}};

static const ev_instance fleet_work_instances[] = {
    {.module = &nodebook_module, .state = &fleet_book_state, .state_bytes = sizeof fleet_book_state},
    {.module = &nodeplace_module, .state = &fleet_place_state, .initial = &fleet_place_initial,
     .state_bytes = sizeof fleet_place_state},
};

static const ev_subsystem fleet_subsystems[] = {
    {.name = "work", .catalog = &fleet_work_catalog, .instances = fleet_work_instances,
     .instance_count = sizeof fleet_work_instances / sizeof fleet_work_instances[0]},
};

static const ev_kind_ref fleet_inputs[] = {
    {WORK_REPORT, &nodework_report_entry},
    {WORK_REFUSED, &nodework_refused_entry},
    {WORK_JOB_WANTED, &nodework_job_wanted_entry},
    {WORK_NODE_CHANGED, &nodework_node_changed_entry},
};

static const ev_kind_ref fleet_outlets[] = {
    {WORK_WANT, &nodework_want_entry},
};

const ev_system fleet_system = {
    .name = "fleet",
    .subsystems = fleet_subsystems,
    .subsystem_count = sizeof fleet_subsystems / sizeof fleet_subsystems[0],
    .inputs = fleet_inputs,
    .input_count = sizeof fleet_inputs / sizeof fleet_inputs[0],
    .outlets = fleet_outlets,
    .outlet_count = sizeof fleet_outlets / sizeof fleet_outlets[0],
    .step_bytes = FLEET_STEP_BYTES,
    .inbox_bytes = FLEET_INBOX_BYTES,
    .inbox_inputs = FLEET_INBOX_INPUTS,
};
