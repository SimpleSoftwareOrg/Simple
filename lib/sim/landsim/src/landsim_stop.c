#include <stddef.h>
#include <string.h>

#include "lib/sim/landsim/src/landsim_internal.h"

static bool is_main_known(const landsim *sim) {
    const landline *line = &sim->state.line;
    const uint32_t count = sim->world->move_count;
    return line->main_number == count || line->main_digest == sim->world->moves[count - 1u].digest;
}

static bool was_main(const landworld *world, uint64_t digest) {
    for (uint32_t move = 0; move < world->move_count; move++) {
        if (world->moves[move].digest == digest) return true;
    }
    return false;
}

void landsim_follow_main(landsim *sim) {
    const landline_fact fact = {.kind = LANDLINE_MAIN_MOVED, .main_number = sim->world->move_count};
    if (!is_main_known(sim)) landsim_put_fact(sim, &fact);
}

void landsim_finish_landing(landsim *sim) {
    const landline *line = &sim->state.line;
    const landworld_stack stack = landsim_stack(line, line->landing);
    const landline_fact fact = {.kind = LANDLINE_LANDED, .digest = landline_digest(line, line->landing)};
    if (line->landing == 0) return;
    if (!was_main(sim->world, fact.digest)) {
        if (!is_main_known(sim)) return;
        landscore_landed(sim->score, sim->world, &stack);
        if (landworld_move_main(sim->world, &stack, fact.digest) != LANDWORLD_OK) sim->stuck = true;
    }
    landsim_put_fact(sim, &fact);
}

void landsim_send_back(landsim *sim, uint32_t change) {
    landscore_sent_back(sim->score, sim->world, change & UINT16_MAX);
    landworld_send_back(sim->world, change);
}

void landsim_keep_lost(landsim *sim) {
    if (sim->setup->stop.lost != NULL) memcpy(sim->setup->stop.lost, &sim->state, sizeof sim->state);
}

static void lose_all(landsim *sim) {
    if (sim->setup->stop.moment != LANDSIM_BEFORE_THE_RECORD) landsim_keep_lost(sim);
    memset(&sim->state, 0, sizeof sim->state);
    memset(&sim->next, 0, sizeof sim->next);
    memset(sim->is_judged, 0, sizeof sim->is_judged);
    memset(sim->open, 0, sizeof sim->open);
}

static void do_the_last_action(landsim *sim) {
    const landline_fact *last = &sim->setup->log[sim->records - 1u].fact;
    if (last->kind == LANDLINE_LEFT && last->why == LANDLINE_SENT_BACK) landsim_send_back(sim, last->change);
    landsim_finish_landing(sim);
}

void landsim_start_again(landsim *sim) {
    const uint32_t left_s = sim->setup->ends_s - sim->world->now_s;
    const uint32_t lasts_s = sim->setup->stop.lasts_s < left_s ? sim->setup->stop.lasts_s : left_s;
    lose_all(sim);
    sim->stopped = false;
    sim->stops++;
    if (!landworld_advance(sim->world, sim->world->now_s + lasts_s)) sim->stuck = true;
    for (uint32_t index = 0; index < sim->records; index++) {
        if (!landsim_fold(&sim->state, &sim->setup->log[index])) sim->stuck = true;
    }
    if (sim->records > 0) do_the_last_action(sim);
}
