#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/mod/nodework/nodebook/nodebook.h"
#include "lib/mod/nodework/nodeplace/nodeplace.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/sim/fleetsim/tests/fleetkit_app.h"

enum { KINDS = 64, REFS = 64, INSTANCES = 4, SCRATCH_BYTES = 8192, STEP_BYTES = 65536, GROUP_BYTES = 131072, BLOCK_BYTES = 4096,
       GROUP_STEPS = 64, INBOX_BYTES = 16384, MEMORY_BYTES = 1048576 };

typedef struct app_room {
    _Alignas(8) unsigned char memory[MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
    evplan_kind kinds[KINDS];
    evplan_ref refs[REFS];
    evplan_instance instances[INSTANCES];
} app_room;

static app_room live_room;
static app_room replay_room;
static nodebook_state book;
static nodebook_state kept_book;
static nodeplace_state placement;
static nodeplace_state kept_placement;
static nodeplace_state initial;

static const ev_entry *const entries[] = {
    &nodework_report_entry, &nodework_want_entry, &nodework_refused_entry, &nodework_beat_entry,
    &nodework_job_wanted_entry, &nodework_node_changed_entry, &nodework_look_entry, &nodework_placed_entry,
    &nodework_ended_entry, &nodework_not_started_entry, &nodework_job_dropped_entry,
};
static const ev_catalog *const libraries[] = {&nodework_library};
static const ev_catalog catalog = {.name = "demo.fleet", .scope = 1, .entries = entries,
                                   .entry_count = sizeof entries / sizeof entries[0], .libraries = libraries, .library_count = 1};
static ev_instance instances[] = {
    {.module = &nodebook_module, .state = &book, .state_bytes = sizeof book},
    {.module = &nodeplace_module, .state = &placement, .initial = &initial, .state_bytes = sizeof placement},
};
static const ev_subsystem subsystem = {.name = "fleet", .catalog = &catalog, .instances = instances,
                                       .instance_count = sizeof instances / sizeof instances[0]};
static const ev_kind_ref inputs[] = {
    {FLEETKIT_REPORT, &nodework_report_entry},
    {FLEETKIT_REFUSED, &nodework_refused_entry},
    {FLEETKIT_JOB_WANTED, &nodework_job_wanted_entry},
    {FLEETKIT_NODE_CHANGED, &nodework_node_changed_entry},
};
static const ev_kind_ref outlets[] = {
    {FLEETKIT_WANT, &nodework_want_entry},
    {FLEETKIT_ENDED, &nodework_ended_entry},
    {FLEETKIT_NOT_STARTED, &nodework_not_started_entry},
    {FLEETKIT_JOB_DROPPED, &nodework_job_dropped_entry},
};
static ev_system head_system = {.name = "demo", .subsystems = &subsystem, .subsystem_count = 1, .inputs = inputs,
                                .input_count = sizeof inputs / sizeof inputs[0], .outlets = outlets,
                                .outlet_count = sizeof outlets / sizeof outlets[0], .step_bytes = STEP_BYTES,
                                .inbox_bytes = INBOX_BYTES};
static const ev_system *const systems[] = {&head_system};
static const ev_application application = {.name = "demo", .systems = systems, .system_count = 1};

void fleetkit_app_place_with(const ev_module *placement_module) {
    instances[1].module = placement_module;
}

evhost_config fleetkit_app_config(uint32_t cluster, uint32_t inbox_inputs) {
    evhost_config config = {.application = &application, .scratch = live_room.scratch, .scratch_bytes = SCRATCH_BYTES,
                            .group_bytes = GROUP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = BLOCK_BYTES,
                            .group_steps = GROUP_STEPS, .refusal_limit = 1};
    head_system.inbox_inputs = inbox_inputs;
    initial.setup = (nodeplace_setup){.rule = NODEPLACE_FIRST_FIT, .cluster = cluster};
    config.tables = (evplan_tables){live_room.kinds, KINDS, live_room.refs, REFS, live_room.instances, INSTANCES};
    config.memory = (evhost_memory){live_room.memory, MEMORY_BYTES};
    config.reserve_bytes = evhost_drain_bytes(&config);
    return config;
}

fleetsim_kinds fleetkit_app_kinds(void) {
    return (fleetsim_kinds){.job_wanted = FLEETKIT_JOB_WANTED, .report = FLEETKIT_REPORT, .refused = FLEETKIT_REFUSED,
                            .node_changed = FLEETKIT_NODE_CHANGED, .want = FLEETKIT_WANT};
}

const nodebook_state *fleetkit_app_book(void) {
    return &book;
}

bool fleetkit_app_folds_same(ports_kfs_t files) {
    static evreplay replay;
    static rawfile_guard guard;
    static evreplay_report report;
    const evreplay_config config = {
        .application = &application, .files = files, .file_name = core_str_from_cstr("events"), .guard = &guard,
        .tables = {replay_room.kinds, KINDS, replay_room.refs, REFS, replay_room.instances, INSTANCES},
        .memory = replay_room.memory, .memory_bytes = MEMORY_BYTES, .scratch = replay_room.scratch,
        .scratch_bytes = SCRATCH_BYTES, .group_bytes = GROUP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES};
    kept_book = book;
    kept_placement = placement;
    memset(&book, 0, sizeof book);
    memset(&placement, 0, sizeof placement);
    return evreplay_run(&replay, &config, &report) == EVREPLAY_SAME && memcmp(&kept_book, &book, sizeof book) == 0 &&
           memcmp(&kept_placement, &placement, sizeof placement) == 0;
}
