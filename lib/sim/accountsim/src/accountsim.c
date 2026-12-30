#include "lib/sim/accountsim/accountsim.h"

#include <stddef.h>
#include <string.h>

#include "lib/sim/accountsim/src/accountsim_window.h"

enum { ROUND_BITS = 8 };

static bool turns_hold(const accountsim_script *script) {
    for (uint32_t index = 0; index < script->turn_count; index++) {
        const accountsim_turn *turn = &script->turns[index];
        if (turn->fault >= ACCOUNTSIM_FAULTS || (turn->box != NULL && turn->command_ms != 0)) return false;
    }
    return true;
}

static bool script_holds(const accountsim_script *script) {
    uint64_t chances = 0;
    if (script->turn_count == 0 || script->turn_count > ACCOUNTSIM_TURNS || script->model >= ACCOUNTSIM_MODELS) return false;
    for (uint32_t word = 0; word < ACCOUNTSIM_FAULTS; word++) chances += script->chances[word];
    if (script->chances[ACCOUNTSIM_NOTHING] != 0 || chances > ACCOUNTSIM_CERTAIN) return false;
    return turns_hold(script);
}

bool accountsim_init(accountsim *sim, const accountsim_setup *setup) {
    memset(sim, 0, sizeof *sim);
    if (setup->account_count > ACCOUNTSIM_ACCOUNTS) return false;
    for (uint32_t account = 0; account < setup->account_count; account++) {
        const accountsim_account *owner = &setup->accounts[account];
        if (owner->window_count > ACCOUNTSIM_WINDOWS) return false;
        for (uint32_t index = 0; index < owner->window_count; index++) {
            if (!accountsim_window_holds(&owner->windows[index])) return false;
        }
    }
    sim->accounts = setup->accounts;
    sim->account_count = setup->account_count;
    sim->now_ms = setup->now_ms;
    sim->hooks = setup->hooks;
    simrng_seed(&sim->random, setup->seed);
    return true;
}

static uint64_t later(uint64_t left_ms, uint64_t right_ms) {
    return left_ms > right_ms ? left_ms : right_ms;
}

accountsim_rc accountsim_start(accountsim *sim, uint32_t session, const accountsim_script *script, const accountsim_place *place) {
    accountsim_session *row;
    uint32_t rounds;
    if (session >= ACCOUNTSIM_SESSIONS || sim->sessions[session].state != ACCOUNTSIM_FREE) return ACCOUNTSIM_E_SESSION;
    if (!script_holds(script)) return ACCOUNTSIM_E_SCRIPT;
    if (place->account >= sim->account_count || place->turn >= script->turn_count) return ACCOUNTSIM_E_PLACE;
    row = &sim->sessions[session];
    rounds = row->rounds;
    *row = (accountsim_session){.script = script, .place = *place, .state = ACCOUNTSIM_READY, .rounds = rounds + 1u};
    row->due_ms = later(place->at_ms, sim->now_ms);
    simrng_split(&sim->random, (uint64_t)rounds << ROUND_BITS | session, &row->random);
    return ACCOUNTSIM_OK;
}

accountsim_rc accountsim_go_on(accountsim *sim, uint32_t session, const accountsim_place *place) {
    accountsim_session *row;
    if (accountsim_state_of(sim, session) != ACCOUNTSIM_STANDS) return ACCOUNTSIM_E_SESSION;
    row = &sim->sessions[session];
    if (place->account >= sim->account_count || place->turn > row->place.turn) return ACCOUNTSIM_E_PLACE;
    row->place = *place;
    row->due_ms = later(place->at_ms, accountsim_plus(sim->now_ms, 1));
    row->state = ACCOUNTSIM_READY;
    return ACCOUNTSIM_OK;
}

bool accountsim_stop(accountsim *sim, uint32_t session) {
    accountsim_state state = accountsim_state_of(sim, session);
    if (state == ACCOUNTSIM_FREE || state == ACCOUNTSIM_STANDS) return false;
    sim->sessions[session].state = ACCOUNTSIM_STANDS;
    sim->sessions[session].due_ms = ACCOUNTSIM_NEVER;
    return true;
}

bool accountsim_box_ended(accountsim *sim, uint32_t session, uint64_t at_ms) {
    if (accountsim_state_of(sim, session) != ACCOUNTSIM_IN_A_BOX) return false;
    sim->sessions[session].state = ACCOUNTSIM_IN_A_COMMAND;
    sim->sessions[session].due_ms = later(at_ms, sim->now_ms);
    return true;
}

accountsim_state accountsim_state_of(const accountsim *sim, uint32_t session) {
    return session < ACCOUNTSIM_SESSIONS ? sim->sessions[session].state : ACCOUNTSIM_FREE;
}

uint64_t accountsim_next_ms(const accountsim *sim) {
    uint64_t next_ms = ACCOUNTSIM_NEVER;
    for (uint32_t index = 0; index < ACCOUNTSIM_SESSIONS; index++) {
        const accountsim_session *row = &sim->sessions[index];
        if (row->state != ACCOUNTSIM_FREE && row->due_ms < next_ms) next_ms = row->due_ms;
    }
    return next_ms;
}
