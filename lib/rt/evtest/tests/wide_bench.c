#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_internal.h"
#include "lib/rt/evtest/tests/wide_parts.h"

enum { AREA_BYTES = 4096, SCRATCH_BYTES = 64, JOURNAL_BYTES = 65536, STEP_BYTES = 1024, WIDE_TIME = 5000 };

enum { PAIR_KINDS = 8, PAIR_REFS = 16, PAIR_INSTANCES = 8, PAIR_SEQ = 41 };

static _Alignas(8) unsigned char wide_area[AREA_BYTES];
static _Alignas(8) unsigned char wide_scratch[SCRATCH_BYTES];
static _Alignas(8) unsigned char wide_journal[JOURNAL_BYTES];
static ev_instance wide_instances[2];
static ev_subsystem wide_subsystem;
static ev_instance far_instance;
static ev_subsystem far_subsystem;
static ev_system pair_wide;
static ev_system pair_far;
static const ev_system *const pair_systems[] = {&pair_wide, &pair_far};
static const ev_application pair_application = {.name = "pair", .systems = pair_systems, .system_count = 2};
static evplan pair_plan;
static evplan_kind pair_kinds[PAIR_KINDS];
static evplan_ref pair_refs[PAIR_REFS];
static evplan_instance pair_instances[PAIR_INSTANCES];
static evtest pair_bench;

static ev_instance instance_of(wide_place place, void *state) {
    return (ev_instance){.module = &evtest_wide_modules[place], .state = state, .state_bytes = WIDE_BYTES};
}

static void seat(void *near_state) {
    wide_instances[0] = instance_of(WIDE_OWN, &evtest_wide_states[WIDE_OWN]);
    wide_instances[1] = instance_of(WIDE_NEAR, near_state);
    far_instance = instance_of(WIDE_FAR, &evtest_wide_states[WIDE_FAR]);
    wide_subsystem = (ev_subsystem){.name = "wide", .catalog = &evtest_wide_catalog, .instances = wide_instances,
                                    .instance_count = 2};
    far_subsystem = (ev_subsystem){.name = "far", .catalog = &evtest_wide_far_catalog, .instances = &far_instance,
                                   .instance_count = 1};
}

bool evtest_wide_open_on(evtest_kit *kit, void *near_state) {
    evtest_config config = {.system_name = "wide", .subsystem = &wide_subsystem, .module = "wide.hand",
                            .area = wide_area, .area_bytes = sizeof wide_area, .scratch = wide_scratch,
                            .scratch_bytes = sizeof wide_scratch};
    evtest_kit_config extra = {.journal = wide_journal, .journal_bytes = sizeof wide_journal,
                               .step_bytes = STEP_BYTES, .inputs = evtest_wide_inputs, .input_count = 1};
    seat(near_state);
    return evtest_kit_open(kit, &config, &extra, NULL) == EVTEST_OK;
}

bool evtest_wide_open(evtest_kit *kit) {
    return evtest_wide_open_on(kit, &evtest_wide_states[WIDE_NEAR]);
}

static evtest_event event_of(const wide_order *order) {
    return (evtest_event){.kind = WIDE_GO, .len = sizeof *order, .payload = order, .time_us = WIDE_TIME};
}

evtest_rc evtest_wide_deliver(evtest_kit *kit, const wide_order *order) {
    evtest_event event = event_of(order);
    return evtest_kit_deliver(kit, &event);
}

evtest_rc evtest_wide_step(evtest_kit *kit, const wide_order *order) {
    evtest_event event = event_of(order);
    return evtest_kit_step(kit, &event);
}

static ev_system system_of(const ev_subsystem *subsystem, const ev_kind_ref *inputs) {
    return (ev_system){.name = subsystem->name, .subsystems = subsystem, .subsystem_count = 1, .inputs = inputs,
                       .input_count = 1, .step_bytes = STEP_BYTES};
}

bool evtest_wide_pair_open(void) {
    evplan_args args = {.application = &pair_application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = pair_kinds, .kind_cap = PAIR_KINDS, .refs = pair_refs,
                                   .ref_cap = PAIR_REFS, .instances = pair_instances,
                                   .instance_cap = PAIR_INSTANCES}};
    evwire_report report;
    seat(&evtest_wide_states[WIDE_NEAR]);
    pair_wide = system_of(&wide_subsystem, evtest_wide_inputs);
    pair_far = system_of(&far_subsystem, evtest_wide_far_inputs);
    return evplan_build(&pair_plan, &args, &report) == EVPLAN_OK;
}

evstep_rc evtest_wide_pair_step(const wide_order *order, bool helped, evstep_result *result) {
    evstep_engine engine = {.plan = &pair_plan, .scratch = wide_scratch, .scratch_bytes = sizeof wide_scratch,
                            .check_states = true};
    evstep_told told = {.engine = engine,
                        .teller = {.zeros = helped ? evtest_zeros : NULL, .context = &pair_bench}};
    evstep_input input = {.system = 0, .payload = (const unsigned char *)order,
                          .head = {.len = sizeof *order, .kind = WIDE_GO, .seq = PAIR_SEQ, .time_us = WIDE_TIME}};
    evstep_area area = {.bytes = wide_area, .used = 0, .cap = sizeof wide_area};
    evstep_rc stepped;
    memset(wide_area, 0, sizeof wide_area);
    memset(result, 0, sizeof *result);
    evtest_pages_begin(&pair_bench);
    stepped = evstep_run_told(&told, &input, &area, result);
    evtest_pages_end(&pair_bench);
    return stepped;
}

static bool scan_finds(const unsigned char *bytes, uint32_t count) {
    evtest_page_scan scan = evtest_pages_inside(bytes, count);
    evtest_page_run run;
    int32_t file = evtest_sys_pages_open();
    uint32_t number;
    if (file == EVTEST_NO_FILE) return false;
    number = evtest_sys_pages_scan(file, &scan, &run, 1);
    evtest_sys_pages_close(file);
    return number == 1 && run.marks == EVTEST_ZERO_MARK;
}

bool evtest_wide_knows(void) {
    static wide_state blank;
    static volatile unsigned char seen;
    seen = blank.bytes[2 * WIDE_PAGE];
    return seen == 0 && scan_finds(blank.bytes + WIDE_PAGE, 2 * WIDE_PAGE);
}

bool evtest_wide_unused(const unsigned char *place) {
    const unsigned char *page = place - evtest_address_of(place) % WIDE_PAGE;
    return scan_finds(page, WIDE_PAGE);
}
