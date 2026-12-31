#include <stddef.h>

#include "lib/sim/accountsim/src/accountsim_window.h"

static const accountsim_turn *turn_of(const accountsim_session *row) {
    return &row->script->turns[row->place.turn];
}

static void tell(accountsim *sim, uint32_t session, accountsim_word word, uint64_t back_ms) {
    const accountsim_session *row = &sim->sessions[session];
    const accountsim_news news = {.at_ms = sim->now_ms,
                                  .back_ms = back_ms,
                                  .box = word == ACCOUNTSIM_WANTS_A_BOX ? turn_of(row)->box : NULL,
                                  .session = session,
                                  .turn = row->place.turn,
                                  .account = row->place.account,
                                  .machine = row->place.machine,
                                  .word = word};
    sim->hooks.ops->told(sim->hooks.context, &news);
}

static void stand(accountsim *sim, uint32_t session, accountsim_word word, uint64_t back_ms) {
    sim->sessions[session].state = ACCOUNTSIM_STANDS;
    sim->sessions[session].due_ms = ACCOUNTSIM_NEVER;
    tell(sim, session, word, back_ms);
}

static accountsim_word fault_of(accountsim_session *row, uint64_t drawn) {
    uint64_t mark = (uint64_t)1 << row->place.turn;
    if (turn_of(row)->fault != ACCOUNTSIM_NOTHING && (row->said & mark) == 0) {
        row->said |= mark;
        return turn_of(row)->fault;
    }
    for (uint32_t word = ACCOUNTSIM_LIMIT; word < ACCOUNTSIM_FAULTS; word++) {
        if (drawn < row->script->chances[word]) return word;
        drawn -= row->script->chances[word];
    }
    return ACCOUNTSIM_NOTHING;
}

static bool is_elsewhere(const accountsim_session *row) {
    return row->has_read && (row->read_at.account != row->place.account || row->read_at.machine != row->place.machine);
}

static void think(accountsim *sim, accountsim_session *row, accountsim_word word) {
    const accountsim_turn *turn = turn_of(row);
    bool silent = word == ACCOUNTSIM_NO_ANSWER;
    uint64_t tokens[ACCOUNTSIM_KINDS] = {turn->tokens[ACCOUNTSIM_READ], turn->tokens[ACCOUNTSIM_CACHED], 0};
    if (is_elsewhere(row)) tokens[ACCOUNTSIM_READ] += turn->again;
    if (!silent) tokens[ACCOUNTSIM_WRITTEN] = turn->tokens[ACCOUNTSIM_WRITTEN];
    accountsim_charge(sim, row, tokens);
    row->has_read = true;
    row->read_at = row->place;
    row->word = word;
    row->state = ACCOUNTSIM_THINKS;
    row->due_ms = accountsim_plus(sim->now_ms, silent ? row->script->silent_ms : turn->think_ms);
}

static void begin_turn(accountsim *sim, uint32_t session) {
    accountsim_session *row = &sim->sessions[session];
    uint64_t drawn = simrng_below(&row->random, ACCOUNTSIM_CERTAIN);
    uint64_t back_ms = accountsim_full_until(sim, row->place.account, row->script->model);
    accountsim_word word = ACCOUNTSIM_LIMIT;
    if (back_ms != 0) {
        stand(sim, session, word, sim->accounts[row->place.account].hides_reset ? ACCOUNTSIM_NEVER : back_ms);
        return;
    }
    word = fault_of(row, drawn);
    if (word == ACCOUNTSIM_NOTHING || word == ACCOUNTSIM_NO_ANSWER || word == ACCOUNTSIM_NO_RESULT) {
        think(sim, row, word);
        return;
    }
    back_ms = ACCOUNTSIM_NEVER;
    if (word == ACCOUNTSIM_LIMIT && row->script->limit_ms != 0) back_ms = accountsim_plus(sim->now_ms, row->script->limit_ms);
    stand(sim, session, word, back_ms);
}

static void end_thinking(accountsim *sim, uint32_t session) {
    accountsim_session *row = &sim->sessions[session];
    if (row->word != ACCOUNTSIM_NOTHING) {
        stand(sim, session, row->word, ACCOUNTSIM_NEVER);
        return;
    }
    row->state = ACCOUNTSIM_IN_A_COMMAND;
    row->due_ms = accountsim_plus(sim->now_ms, turn_of(row)->command_ms);
    if (turn_of(row)->box == NULL) return;
    row->state = ACCOUNTSIM_IN_A_BOX;
    row->due_ms = ACCOUNTSIM_NEVER;
    tell(sim, session, ACCOUNTSIM_WANTS_A_BOX, ACCOUNTSIM_NEVER);
}

static void end_turn(accountsim *sim, uint32_t session) {
    accountsim_session *row = &sim->sessions[session];
    if (row->place.turn + 1u == row->script->turn_count) {
        row->state = ACCOUNTSIM_FREE;
        tell(sim, session, ACCOUNTSIM_DONE, ACCOUNTSIM_NEVER);
        return;
    }
    row->place.turn++;
    row->state = ACCOUNTSIM_READY;
}

static void step(accountsim *sim, uint32_t session) {
    accountsim_state state = sim->sessions[session].state;
    if (state == ACCOUNTSIM_READY) begin_turn(sim, session);
    else if (state == ACCOUNTSIM_THINKS) end_thinking(sim, session);
    else end_turn(sim, session);
}

static bool is_due(const accountsim *sim, uint32_t session) {
    accountsim_state state = sim->sessions[session].state;
    bool moves = state == ACCOUNTSIM_READY || state == ACCOUNTSIM_THINKS || state == ACCOUNTSIM_IN_A_COMMAND;
    return moves && sim->sessions[session].due_ms <= sim->now_ms;
}

static void settle(accountsim *sim) {
    bool again = true;
    while (again) {
        again = false;
        for (uint32_t session = 0; session < ACCOUNTSIM_SESSIONS; session++) {
            while (is_due(sim, session)) {
                step(sim, session);
                again = true;
            }
        }
    }
}

void accountsim_advance(accountsim *sim, uint64_t now_ms) {
    settle(sim);
    while (sim->now_ms < now_ms) {
        uint64_t next_ms = accountsim_next_ms(sim);
        sim->now_ms = next_ms < now_ms ? next_ms : now_ms;
        settle(sim);
    }
}
