#include "lib/base/core/narrow.h"
#include "lib/sim/landsim/src/landsim_internal.h"

enum { FAILURES_IN_A_ROW = 2, LEAST_PAUSE_S = 60, MOST_PAUSE_S = 3600, ENOUGH_WITNESSES = 2, PAUSE_GROWTH = 2, MAJORITY_PARTS = 2 };

void landsim_note_run(landsim_state *state, const landbook_run *run) {
    const landbook_rc rc = landbook_add(state->book, LANDSIM_ROWS, run);
    const landbook_seen seen = landbook_look(state->book, LANDSIM_ROWS, &run->key);
    const bool is_contradiction = rc == LANDBOOK_ADDED && seen.green && seen.reds > 0;
    if (!is_contradiction && rc != LANDBOOK_PUSHED_OUT) return;
    for (uint32_t machine = 0; machine < LANDWORLD_MACHINES; machine++) {
        state->machines[machine].doubts = landbook_doubts(state->book, LANDSIM_ROWS, machine);
    }
}

static void pause(landsim_machine *machine, uint32_t time_s) {
    machine->pause_s = machine->pause_s == 0 ? LEAST_PAUSE_S : PAUSE_GROWTH * machine->pause_s;
    if (machine->pause_s > MOST_PAUSE_S) machine->pause_s = MOST_PAUSE_S;
    machine->rests_until_s = time_s + machine->pause_s;
}

void landsim_note_end(landsim_machine *machine, landsim_end end, uint32_t time_s) {
    if (end == LANDSIM_STOPPED) return;
    if (end == LANDSIM_ANSWERED) *machine = (landsim_machine){.doubts = machine->doubts};
    if (end == LANDSIM_ANSWERED) return;
    if (end == LANDSIM_FAILED) machine->failures++;
    if (end == LANDSIM_SILENT || machine->pause_s > 0 || machine->failures >= FAILURES_IN_A_ROW) pause(machine, time_s);
}

void landsim_note_try(landsim_state *state, const landline_fact *fact) {
    landsim_tries *tries = state->tries;
    for (const landline_build *build = state->line.builds; build->number != fact->build; build++) tries++;
    if (tries->digest != fact->digest) *tries = (landsim_tries){.digest = fact->digest};
    tries->machines |= UINT64_C(1) << fact->machine;
}

uint32_t landsim_tried(const landsim_state *state, uint64_t digest) {
    uint32_t out = 0;
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        if (state->tries[index].digest == digest) {
            return core_narrow_u32(state->tries[index].machines, &out) ? out : UINT32_MAX;
        }
    }
    return 0;
}

bool landsim_is_out(const landsim_state *state, uint32_t machines, uint32_t machine) {
    const uint32_t doubts = state->machines[machine].doubts;
    uint32_t before = 0;
    for (uint32_t other = 0; other < machines; other++) {
        const uint32_t others = state->machines[other].doubts;
        if (others > doubts || (others == doubts && other < machine)) before++;
    }
    return doubts >= LANDSIM_DOUBTS && before < machines / MAJORITY_PARTS;
}

bool landsim_may_work(const landsim *sim, uint32_t machine) {
    if (landsim_is_out(&sim->state, sim->world->plan->config.machines, machine)) return false;
    return sim->state.machines[machine].rests_until_s <= sim->world->now_s;
}

uint32_t landsim_red_machines(const landsim_state *state, const landbook_key *key) {
    const landbook_row *row = state->book;
    const landbook_row *end = row + LANDSIM_ROWS;
    uint32_t machines = 0;
    while (row < end && (row->check != key->check || row->tree != key->tree)) row++;
    for (uint32_t red = 0; row < end && red < row->reds; red++) machines |= UINT32_C(1) << row->red_machines[red];
    return machines;
}

uint32_t landsim_witnesses(const landsim *sim, const landbook_key *key) {
    const uint32_t red = landsim_red_machines(&sim->state, key);
    const uint32_t machines = sim->world->plan->config.machines;
    for (uint32_t machine = 0; machine < machines; machine++) {
        const bool has_told = (red >> machine & 1u) != 0;
        if (has_told || sim->state.machines[machine].pause_s > 0) continue;
        if (!landsim_is_out(&sim->state, machines, machine)) return 1;
    }
    return ENOUGH_WITNESSES;
}
