#include <stddef.h>

#include "lib/base/core/bytes.h"
#include "lib/sim/landsim/src/landsim_internal.h"

enum { NO_MACHINE = LANDWORLD_MACHINES };

static const uint64_t RAN_BEFORE = UINT64_C(1) << CORE_BITS_OF_32;

bool landsim_is_run_open(const landsim_state *state, uint32_t machine) {
    return state->is_busy[machine] && state->runs[machine].number == state->last_jobs[machine];
}

static bool was_asked(const landbook_run *run, const landbook_key *key) {
    return key != NULL && run->number != 0 && run->key.tree == key->tree && run->key.check == key->check;
}

static bool has_free_machine(const landsim *sim) {
    uint32_t machine = 0;
    while (machine < sim->world->plan->config.machines && (sim->state.is_busy[machine] || !landsim_may_work(sim, machine))) machine++;
    return machine < sim->world->plan->config.machines;
}

static uint32_t free_machine(const landsim *sim, uint32_t ran, const landbook_key *key, bool only_new) {
    const landsim_state *state = &sim->state;
    uint64_t best_rank = UINT64_MAX;
    uint32_t best = NO_MACHINE;
    for (uint32_t machine = 0; machine < sim->world->plan->config.machines; machine++) {
        const bool has_run = (ran >> machine & 1u) != 0;
        const bool is_repeat = was_asked(&state->runs[machine], key);
        const uint64_t rank = state->last_jobs[machine] + (has_run || is_repeat) * RAN_BEFORE;
        if (is_repeat && landsim_is_run_open(state, machine)) return NO_MACHINE;
        if (state->is_busy[machine] || !landsim_may_work(sim, machine) || (only_new && has_run) || rank >= best_rank) continue;
        best = machine;
        best_rank = rank;
    }
    return best;
}

void landsim_ask_run(landsim *sim, const landworld_stack *stack, uint32_t check, landsim_wish wish) {
    const landbook_key key = {landworld_key(sim->world, stack, check), check};
    const uint32_t ran = has_free_machine(sim) ? landsim_red_machines(&sim->state, &key) : 0;
    const uint32_t machine = free_machine(sim, ran, &key, wish == LANDSIM_OTHER_MACHINE);
    const landworld_order order = {.stack = *stack, .machine = machine, .slots = sim->setup->machine_slots};
    landsim_job *job;
    sim->next = (landsim_record){.kind = LANDSIM_RUN_ASKED, .run = {.key = key, .number = sim->state.newest + 1u, .machine = machine}};
    sim->next.run_is_on_repairs = wish == LANDSIM_LOOK_AT_REPAIRS;
    if (machine == NO_MACHINE || !landsim_put(sim)) return;
    job = landsim_new_job(sim);
    job->run = sim->next.run;
    job->is_build = false;
    landsim_open_job(sim, job, landworld_run(sim->world, &order, check, &job->answer));
    landscore_ran(sim->score, &job->answer);
}

void landsim_start_build(landsim *sim) {
    const landrule_build next = sim->setup->next_build(&sim->state.line, sim->world->now_s);
    const uint32_t machine = free_machine(sim, landsim_tried(&sim->state, next.digest), NULL, false);
    const landworld_order order = {.stack = landsim_stack(&sim->state.line, next.depth), .machine = machine, .slots = sim->setup->machine_slots};
    const landline_fact fact = {.kind = LANDLINE_BUILD_STARTED, .digest = next.digest, .build = sim->state.newest + 1u,
                                .depth = next.depth, .machine = machine, .time_s = sim->world->now_s};
    landsim_job *job;
    if (next.step != LANDRULE_START || machine == NO_MACHINE || !landsim_put_fact(sim, &fact)) return;
    job = landsim_new_job(sim);
    job->run = (landbook_run){.number = fact.build, .machine = machine};
    job->is_build = true;
    landsim_open_job(sim, job, landworld_build(sim->world, &order, &job->answer));
    landscore_built(sim->score, &job->answer);
}

static void end_build(landsim *sim, const landline_build *build) {
    const landrule_build next = sim->setup->next_build(&sim->state.line, sim->world->now_s);
    const bool is_late = next.step == LANDRULE_VOID && next.number == build->number;
    const landline_fact fact = {.kind = LANDLINE_BUILD_ENDED, .build = build->number, .machine = build->machine, .how = LANDLINE_VOID};
    uint32_t depth;
    if (is_late || !landline_depth_of(&sim->state.line, build->digest, &depth)) landsim_note_fact(sim, &fact);
}

void landsim_end_late_jobs(landsim *sim) {
    const landsim_state *state = &sim->state;
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &state->line.builds[index];
        if (build->number != 0 && build->how == LANDLINE_RUNNING) end_build(sim, build);
    }
    for (uint32_t machine = 0; machine < LANDWORLD_MACHINES; machine++) {
        if (!landsim_is_run_open(state, machine) || sim->world->now_s - state->began_s[machine] < LANDSIM_VOID_S) continue;
        sim->next = (landsim_record){.kind = LANDSIM_RUN_ANSWERED, .run = state->runs[machine], .run_is_void = true};
        landsim_note(sim);
    }
}
