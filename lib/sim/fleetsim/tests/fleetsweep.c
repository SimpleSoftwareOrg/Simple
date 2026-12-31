#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/sim/fleetsim/tests/fleetkit_app.h"
#include "lib/sim/fleetsim/tests/fleetsweep.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/sim/fleetsim/tests/fleetsweep_ledger.h"

enum { DISK_BYTES = 8388608, WALL_SEC = 1700000000, INBOX_INPUTS = 4, LINK_LEAST_MS = 1, LINK_MOST_MS = 20, RETRY_MS = 10000,
       SLICE_MS = 5000, PATIENCE_MS = 1800000 };

static fleetsweep_world world;
static _Alignas(16) unsigned char head_disk[DISK_BYTES];

static const boxsim_script *script_of(void *context, const attemptfile_spec *spec) {
    (void)context;
    return spec->spec_digest[0] < world.ask_count ? &fleetsweep_job_of(&world, spec->spec_digest[0])->script : NULL;
}

static void watch(void *context, const fleetsim_note *note) {
    (void)context;
    fleetsweep_ledger_settle(&world);
    fleetsweep_plant_note(&world, note);
    fleetsweep_ledger_note(&world, note);
}

static bool open_world(const fleetsweep_plan *plan, fleetsweep_plant plant, fleetsweep_result *result) {
    fleetsim_setup setup = {.seed = plan->seed, .wall_sec = WALL_SEC, .hosts = plan->hosts, .cluster = FLEETSWEEP_CLUSTER,
                            .profiles = plan->profiles, .faults = plan->faults, .fault_count = plan->fault_count,
                            .link = {.least_ms = LINK_LEAST_MS, .most_ms = LINK_MOST_MS, .ordered = true},
                            .caller = {NULL, script_of, watch}, .kinds = fleetkit_app_kinds(), .disk = {head_disk, sizeof head_disk}};
    memset(&world, 0, sizeof world);
    memset(result, 0, sizeof *result);
    world.plan = plan;
    world.plant = plant;
    world.result = result;
    world.quiet_ms = fleetsweep_plan_quiet_ms(plan);
    fleetkit_app_place_with(fleetsweep_placement(plant));
    setup.core = fleetkit_app_config(FLEETSWEEP_CLUSTER, INBOX_INPUTS);
    return fleetsim_init(&world.fleet, &setup);
}

static bool run(uint64_t world_ms) {
    return fleetsim_run_to(&world.fleet, world_ms);
}

static bool ask(uint32_t index) {
    const fleetsweep_job *job = &world.plan->jobs[index];
    fleetsweep_ask *row = &world.asks[world.ask_count];
    nodework_job_wanted wanted = {.demand = job->demand, .wall_limit_ms = job->wall_limit_ms, .work_class = job->work_class};
    wanted.spec_digest[0] = testfit_u8(world.ask_count);
    wanted.spec_digest[sizeof wanted.spec_digest - 1u] = 1;
    row->job = index;
    world.ask_count++;
    row->number = fleetsim_ask(&world.fleet, &wanted);
    row->known = row->known || row->number != 0;
    return row->number != 0;
}

static bool may_ask(void) {
    return world.ask_count < FLEETSWEEP_ASKS;
}

static bool ask_until_stored(uint32_t index) {
    bool good = may_ask();
    while (good && !ask(index)) good = may_ask() && run(world.fleet.world_ms + RETRY_MS);
    return good;
}

static bool ask_all(void) {
    bool good = true;
    for (uint32_t index = 0; good && index < world.plan->job_count; index++) {
        const uint32_t at_ms = world.plan->jobs[index].at_ms;
        if (at_ms > world.fleet.world_ms) good = run(at_ms);
        good = good && ask_until_stored(index);
    }
    return good;
}

static bool no_box_is_left(void) {
    bool none = true;
    for (uint32_t host = 1; host < world.plan->hosts; host++) none = none && boxsim_next_ms(&world.fleet.nodes[host].boxes) == BOXSIM_NEVER;
    return none;
}

static bool run_to_the_end(void) {
    const uint64_t last_ms = world.quiet_ms + PATIENCE_MS;
    bool good = run(world.quiet_ms);
    bool done = false;
    while (good && !done && world.fleet.world_ms < last_ms) {
        good = run(world.fleet.world_ms + SLICE_MS);
        if (!no_box_is_left() || !fleetsweep_all_done(&world)) continue;
        fleetsweep_log_read(&world);
        done = fleetsweep_all_done(&world);
    }
    return good;
}

static bool draw_once_more(simrng_t *random) {
    simrng_t twin = *random;
    return simrng_u64(random) == simrng_u64(&twin);
}

static void run_once(const fleetsweep_plan *plan, fleetsweep_plant plant, fleetsweep_result *result) {
    bool good = open_world(plan, plant, result);
    if (good && plant == FLEETSWEEP_EXTRA_DRAW) good = draw_once_more(&world.fleet.net.ways[FLEETSIM_HEAD][1].random);
    good = good && ask_all() && run_to_the_end();
    if (!good || world.fleet.stops != 0) fleetsweep_break(&world, FLEETSWEEP_RUNS, world.fleet.stops);
    result->trace = world.fleet.trace;
    result->world_ms = world.fleet.world_ms;
    fleetsweep_check_end(&world);
    fleetsim_kill(&world.fleet, FLEETSIM_HEAD);
    if (!fleetkit_app_folds_same(simfs_port(&world.fleet.machines[FLEETSIM_HEAD].disk))) fleetsweep_break(&world, FLEETSWEEP_SAME, 0);
}

void fleetsweep_run(const fleetsweep_plan *plan, fleetsweep_plant plant, fleetsweep_result *result) {
    static fleetsweep_result again;
    run_once(plan, plant == FLEETSWEEP_EXTRA_DRAW ? FLEETSWEEP_NO_PLANT : plant, result);
    run_once(plan, plant, &again);
    world.result = result;
    if (again.trace != result->trace) fleetsweep_break(&world, FLEETSWEEP_SAME, again.trace);
}

bool fleetsweep_found(const fleetsweep_result *result, fleetsweep_check check) {
    return (result->broken >> check & 1u) != 0;
}

static uint32_t say_faults(char *text, uint32_t room, const fleetsweep_plan *plan) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < plan->fault_count && used < room; index++) {
        const fleetsim_fault *fault = &plan->faults[index];
        const int said = snprintf(text + used, room - used,
                                  "    {.at_ms = %u, .lasts_ms = %u, .kind = %d, .host = %u, .other = %u, .amount = %d},\n", fault->at_ms,
                                  fault->lasts_ms, (int)fault->kind, fault->host, fault->other, fault->amount);
        used += said > 0 ? (uint32_t)said : 0;
    }
    return used < room ? used : room - 1u;
}

uint32_t fleetsweep_say(char text[FLEETSWEEP_TEXT_BYTES], const fleetsweep_plan *plan, const fleetsweep_result *result) {
    uint32_t used = 0;
    for (uint32_t check = 0; check < FLEETSWEEP_CHECKS; check++) {
        const fleetsweep_find *find = &result->finds[check];
        if ((result->broken >> check & 1u) == 0u) continue;
        used += (uint32_t)snprintf(text + used, FLEETSWEEP_TEXT_BYTES - used, "seed %llu: check %u broken at %llu ms, number %llu\n",
                                   (unsigned long long)plan->seed, check, (unsigned long long)find->world_ms,
                                   (unsigned long long)find->number);
    }
    return used + say_faults(text + used, FLEETSWEEP_TEXT_BYTES - used, plan);
}
