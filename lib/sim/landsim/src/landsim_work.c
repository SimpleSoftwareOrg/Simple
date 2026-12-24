#include <stddef.h>

#include "lib/sim/landsim/src/landsim_internal.h"

enum { NO_MACHINE = LANDWORLD_MACHINES };

static const uint64_t RAN_BEFORE = UINT64_C(1) << 32;

static uint32_t machines_of(const landsim_state *state, const landbook_key *key) {
    uint32_t machines = 0;
    for (uint32_t index = 0; index < LANDSIM_ROWS; index++) {
        const landbook_row *row = &state->book[index];
        if (row->tree != key->tree || row->check != key->check) continue;
        machines |= row->green_machines;
        for (uint32_t red = 0; red < row->reds; red++) machines |= UINT32_C(1) << row->red_machines[red];
    }
    return machines;
}

static bool is_run_open(const landsim_state *state, uint32_t machine) {
    return state->is_busy[machine] && state->runs[machine].number == state->last_jobs[machine];
}

static bool was_asked(const landbook_run *run, const landbook_key *key) {
    return key != NULL && run->number != 0 && run->key.tree == key->tree && run->key.check == key->check;
}

static uint32_t free_machine(const landsim *sim, const landbook_key *key, bool only_new) {
    const landsim_state *state = &sim->state;
    const uint32_t ran = key == NULL ? 0 : machines_of(state, key);
    uint64_t best_rank = UINT64_MAX;
    uint32_t best = NO_MACHINE;
    for (uint32_t machine = 0; machine < sim->world->plan->config.machines; machine++) {
        const bool has_run = (ran >> machine & 1u) != 0;
        const bool is_repeat = was_asked(&state->runs[machine], key);
        const uint64_t rank = state->last_jobs[machine] + (has_run || is_repeat) * RAN_BEFORE;
        if (is_repeat && is_run_open(state, machine)) return NO_MACHINE;
        if (state->is_busy[machine] || (only_new && has_run) || rank >= best_rank) continue;
        best = machine;
        best_rank = rank;
    }
    return best;
}

static void open_job(landsim *sim, uint32_t machine, landworld_rc rc) {
    const landworld_answer *answer = &sim->answers[machine];
    const uint32_t time_s = answer->time_s == 0 ? 1u : answer->time_s;
    sim->ends_s[machine] = answer->end == LANDWORLD_NO_END ? UINT32_MAX : sim->world->now_s + time_s;
    if (rc != LANDWORLD_OK) sim->stuck = true;
}

void landsim_ask_run(landsim *sim, const landworld_stack *stack, uint32_t check, landsim_wish wish) {
    const landbook_key key = {landworld_key(sim->world, stack, check), check};
    const uint32_t machine = free_machine(sim, &key, wish == LANDSIM_OTHER_MACHINE);
    const landworld_order order = {.stack = *stack, .machine = machine, .slots = sim->setup->machine_slots};
    sim->next = (landsim_record){.kind = LANDSIM_RUN_ASKED, .run = {.key = key, .number = sim->state.newest + 1u, .machine = machine}};
    sim->next.run_is_on_repairs = wish == LANDSIM_LOOK_AT_REPAIRS;
    if (machine == NO_MACHINE || !landsim_put(sim)) return;
    open_job(sim, machine, landworld_run(sim->world, &order, check, &sim->answers[machine]));
    landscore_ran(sim->score, &sim->answers[machine]);
}

void landsim_start_build(landsim *sim) {
    const landrule_build next = sim->setup->next_build(&sim->state.line, sim->world->now_s);
    const uint32_t machine = free_machine(sim, NULL, false);
    const landworld_order order = {.stack = landsim_stack(&sim->state.line, next.depth), .machine = machine, .slots = sim->setup->machine_slots};
    const landline_fact fact = {.kind = LANDLINE_BUILD_STARTED, .digest = next.digest, .build = sim->state.newest + 1u,
                                .depth = next.depth, .machine = machine, .time_s = sim->world->now_s};
    if (next.step != LANDRULE_START || machine == NO_MACHINE || !landsim_put_fact(sim, &fact)) return;
    open_job(sim, machine, landworld_build(sim->world, &order, &sim->answers[machine]));
    landscore_built(sim->score, &sim->answers[machine]);
}

static landline_how how_ended(const landsim *sim, const landline_build *build) {
    const landrule_build next = sim->setup->next_build(&sim->state.line, sim->world->now_s);
    uint32_t depth;
    const bool is_done = sim->answers[build->machine].end == LANDWORLD_DONE;
    if (sim->ends_s[build->machine] <= sim->world->now_s) return is_done ? LANDLINE_DONE : LANDLINE_MACHINE_FAILED;
    if (!landline_depth_of(&sim->state.line, build->digest, &depth)) return LANDLINE_VOID;
    return next.step == LANDRULE_VOID && next.number == build->number ? LANDLINE_VOID : LANDLINE_RUNNING;
}

static void end_build(landsim *sim, const landline_build *build, landline_how how) {
    const landworld_answer *answer = &sim->answers[build->machine];
    landline_fact *fact = &sim->next.fact;
    sim->next = (landsim_record){.kind = LANDSIM_FACT, .fact = {.kind = LANDLINE_BUILD_ENDED, .build = build->number, .machine = build->machine, .how = how}};
    fact->required = answer->required;
    fact->seen = how == LANDLINE_DONE ? answer->seen : 0;
    fact->reds = how == LANDLINE_DONE ? answer->reds : 0;
    for (uint32_t index = 0; index < fact->reds && index < LANDLINE_NAMED_REDS; index++) {
        fact->named_reds[index] = answer->red[index];
        sim->next.red_trees[index] = answer->keys[sim->world->plan->checks[answer->red[index]].package];
    }
    if (landsim_put(sim) && how == LANDLINE_DONE) landworld_keep(sim->world, answer);
}

static void end_run(landsim *sim, uint32_t machine) {
    const landworld_answer *answer = &sim->answers[machine];
    const bool is_void = sim->ends_s[machine] > sim->world->now_s;
    if (is_void && sim->world->now_s - sim->state.began_s[machine] < LANDSIM_VOID_S) return;
    sim->next = (landsim_record){.kind = LANDSIM_RUN_ANSWERED, .run = sim->state.runs[machine], .run_is_void = is_void};
    if (!is_void && answer->end == LANDWORLD_DONE) sim->next.run.said = answer->reds > 0 ? LANDBOOK_RED : LANDBOOK_GREEN;
    landsim_put(sim);
}

void landsim_take_answers(landsim *sim) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &sim->state.line.builds[index];
        const bool is_running = build->number != 0 && build->how == LANDLINE_RUNNING;
        const landline_how how = is_running ? how_ended(sim, build) : LANDLINE_RUNNING;
        if (how != LANDLINE_RUNNING) end_build(sim, build, how);
    }
    for (uint32_t machine = 0; machine < LANDWORLD_MACHINES; machine++) {
        if (is_run_open(&sim->state, machine)) end_run(sim, machine);
    }
}
