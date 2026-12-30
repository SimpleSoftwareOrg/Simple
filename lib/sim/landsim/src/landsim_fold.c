#include "lib/sim/landsim/src/landsim_internal.h"

static void keep_reds(landsim_state *state, const landsim_record *record) {
    const landline_fact *fact = &record->fact;
    landbook_run run = {.number = fact->build, .machine = fact->machine, .said = LANDBOOK_RED};
    for (uint32_t index = 0; index < fact->reds && index < LANDLINE_NAMED_REDS; index++) {
        run.key = (landbook_key){record->red_trees[index], fact->named_reds[index]};
        if (landbook_look(state->book, LANDSIM_ROWS, &run.key).reds + 1u < LANDBOOK_REDS) landsim_note_run(state, &run);
    }
}

static bool take_job(landsim_state *state, uint32_t number, uint32_t machine, uint32_t time_s) {
    state->newest = number;
    state->last_jobs[machine] = number;
    state->began_s[machine] = time_s;
    state->is_busy[machine] = true;
    return true;
}

static landsim_end end_of_run(const landsim_record *record) {
    if (record->run_is_void) return LANDSIM_SILENT;
    return record->run.said == LANDBOOK_MACHINE_FAILED ? LANDSIM_FAILED : LANDSIM_ANSWERED;
}

static landsim_end end_of_build(const landline_fact *fact, uint32_t ran_s) {
    if (fact->how == LANDLINE_DONE) return LANDSIM_ANSWERED;
    if (fact->how == LANDLINE_MACHINE_FAILED) return LANDSIM_FAILED;
    return ran_s < LANDRULE_VOID_S ? LANDSIM_STOPPED : LANDSIM_SILENT;
}

static bool fold_fact(landsim_state *state, const landsim_record *record) {
    const landline_fact *fact = &record->fact;
    if (fact->machine >= LANDWORLD_MACHINES || fact->check >= LANDWORLD_CHECKS || landline_apply(&state->line, fact) != LANDLINE_APPLIED) return false;
    if (fact->kind == LANDLINE_BUILD_STARTED) landsim_note_try(state, fact);
    if (fact->kind == LANDLINE_BUILD_STARTED) return take_job(state, fact->build, fact->machine, record->time_s);
    if (fact->kind == LANDLINE_MAIN_RED) state->looked_s[fact->check] = record->time_s;
    if (fact->kind != LANDLINE_BUILD_ENDED) return true;
    state->is_busy[fact->machine] = false;
    landsim_note_end(&state->machines[fact->machine], end_of_build(fact, record->time_s - state->began_s[fact->machine]), record->time_s);
    if (fact->how == LANDLINE_DONE) keep_reds(state, record);
    return true;
}

bool landsim_fold(landsim_state *state, const landsim_record *record) {
    const landbook_run *run = &record->run;
    if (record->kind == LANDSIM_FACT) return fold_fact(state, record);
    if (run->machine >= LANDWORLD_MACHINES || run->key.check >= LANDWORLD_CHECKS) return false;
    if (record->kind == LANDSIM_RUN_ASKED) {
        state->runs[run->machine] = *run;
        if (record->run_is_on_repairs) state->repairs_looked_s[run->key.check] = record->time_s;
        else state->looked_s[run->key.check] = record->time_s;
        return take_job(state, run->number, run->machine, record->time_s);
    }
    if (record->kind != LANDSIM_RUN_ANSWERED || !state->is_busy[run->machine] || state->last_jobs[run->machine] != run->number) return false;
    landsim_note_run(state, run);
    landsim_note_end(&state->machines[run->machine], end_of_run(record), record->time_s);
    state->is_busy[run->machine] = false;
    return true;
}
