#include "lib/sim/accountsim/src/accountsim_window.h"

#include <string.h>

enum { MILLI = 1000 };

bool accountsim_window_holds(const accountsim_window *window) {
    if (window->length_ms == 0 || window->length_ms > ACCOUNTSIM_LENGTH_MOST_MS || window->phase_ms >= window->length_ms) return false;
    if (window->begin != ACCOUNTSIM_FIXED && window->begin != ACCOUNTSIM_FIRST_USE) return false;
    for (uint32_t model = 0; model < ACCOUNTSIM_MODELS; model++) {
        if (window->limit[model] > ACCOUNTSIM_LIMIT_MOST) return false;
    }
    for (uint32_t kind = 0; kind < ACCOUNTSIM_KINDS; kind++) {
        if (window->weight_milli[kind] > ACCOUNTSIM_WEIGHT_MOST) return false;
    }
    return true;
}

static uint64_t end_of(const accountsim_window *window, uint64_t now_ms) {
    uint64_t elapsed_ms = (now_ms % window->length_ms + window->length_ms - window->phase_ms) % window->length_ms;
    if (window->begin == ACCOUNTSIM_FIRST_USE) return accountsim_plus(now_ms, window->length_ms);
    return accountsim_plus(now_ms, window->length_ms - elapsed_ms);
}

static bool is_full(const accountsim_level *level, uint64_t limit, uint32_t model) {
    return limit != 0 && level->used_milli[model] >= limit * MILLI;
}

uint64_t accountsim_full_until(const accountsim *sim, uint32_t account, uint32_t model) {
    const accountsim_account *owner = &sim->accounts[account];
    uint64_t latest_ms = 0;
    for (uint32_t index = 0; index < owner->window_count; index++) {
        const accountsim_level *level = &sim->levels[account][index];
        if (sim->now_ms >= level->until_ms || !is_full(level, owner->windows[index].limit[model], model)) continue;
        if (level->until_ms > latest_ms) latest_ms = level->until_ms;
    }
    return latest_ms;
}

static uint64_t weighed(const accountsim_window *window, const uint64_t *tokens) {
    uint64_t sum = 0;
    for (uint32_t kind = 0; kind < ACCOUNTSIM_KINDS; kind++) sum += tokens[kind] * window->weight_milli[kind];
    return sum;
}

void accountsim_charge(accountsim *sim, const accountsim_session *session, const uint64_t *tokens) {
    const accountsim_account *owner = &sim->accounts[session->place.account];
    uint32_t model = session->script->model;
    for (uint32_t index = 0; index < owner->window_count; index++) {
        accountsim_level *level = &sim->levels[session->place.account][index];
        if (sim->now_ms >= level->until_ms) {
            memset(level, 0, sizeof *level);
            level->until_ms = end_of(&owner->windows[index], sim->now_ms);
        }
        level->used_milli[model] = accountsim_plus(level->used_milli[model], weighed(&owner->windows[index], tokens));
    }
}

accountsim_level accountsim_look(const accountsim *sim, uint32_t account, uint32_t window) {
    accountsim_level level = {.until_ms = ACCOUNTSIM_NEVER};
    if (account >= sim->account_count || window >= sim->accounts[account].window_count) return level;
    if (sim->now_ms < sim->levels[account][window].until_ms) return sim->levels[account][window];
    if (sim->accounts[account].windows[window].begin == ACCOUNTSIM_FIXED) {
        level.until_ms = end_of(&sim->accounts[account].windows[window], sim->now_ms);
    }
    return level;
}
