#include <stddef.h>

#include "lib/sim/checksim/src/checksim_internal.h"
#include "lib/sim/testfit/testfit.h"

static uint64_t true_chance(const checksim *sim, uint32_t index) {
    uint64_t chance = 0;
    for (uint32_t kind = 0; kind < CHECKSIM_KINDS; kind++) {
        const checksim_kind *row = &sim->kinds[index % CHECKSIM_CORNERS][kind];
        if (checksim_has(row->sees, index / CHECKSIM_CORNERS)) chance += row->chance;
    }
    return chance;
}

static void put_totals(checksim *sim, uint32_t index) {
    const checksim_check *check = &sim->checks[index];
    checkfigures_rc said;
    const checkfigures_totals totals = {.check = index + 1u,
                                        .version = check->version,
                                        .wait_ms = check->waited_ms,
                                        .corner = index % CHECKSIM_CORNERS,
                                        .runs = check->runs,
                                        .reds = check->catches + check->false_alarms + check->unsteady,
                                        .catches = check->catches,
                                        .false_alarms = check->false_alarms,
                                        .unsteady = check->unsteady,
                                        .left_out = check->left_out,
                                        .first_day = check->first_day,
                                        .last_day = sim->day,
                                        .wait_timed = check->runs,
                                        .series = 1};
    said = checkfigures_put(sim->rows, CHECKSIM_CHECKS, &totals);
    testfit_sure(said == CHECKFIGURES_APPLIED || said == CHECKFIGURES_NEW_VERSION || said == CHECKFIGURES_REPEATED);
}

static checkrule_figures figures_of(const checksim *sim, uint32_t index) {
    const checkfigures_row *row = checkfigures_find(sim->rows, CHECKSIM_CHECKS, index + 1u, index % CHECKSIM_CORNERS);
    if (row == NULL) return (checkrule_figures){0};
    return (checkrule_figures){.wait_ms = row->wait_ms,
                               .runs = row->runs,
                               .wait_timed = row->wait_timed,
                               .asked_runs = sim->checks[index].asked_runs,
                               .back_runs = row->back_runs,
                               .first_day = row->first_day,
                               .catches = row->catches,
                               .false_alarms = row->false_alarms,
                               .unsteady = row->unsteady,
                               .chance = checkfigures_most(row)};
}

static checkrule_facts facts_of(const checksim *sim, uint32_t index, checksim_slip slip) {
    uint32_t count = sim->report.to_drawn;
    return (checkrule_facts){.state = sim->checks[index].state,
                             .group = sim->checks[index].group,
                             .stage = sim->stage,
                             .today = sim->day,
                             .moves = sim->moves,
                             .move_count = count < CHECKSIM_MOVES ? count : CHECKSIM_MOVES,
                             .reds_drawn = slip.reds_drawn,
                             .reds_before_good = slip.reds_before_good};
}

static void becomes_drawn(checksim *sim, uint32_t index) {
    checksim_check *check = &sim->checks[index];
    if (check->times_drawn == 0) check->drawn_day = sim->day;
    check->times_drawn++;
    sim->moves[sim->report.to_drawn % CHECKSIM_MOVES] = sim->day;
    sim->report.to_drawn++;
    if (true_chance(sim, index) > sim->plan.limits.drawn_chance) sim->report.wrong_moves++;
}

static void comes_back(checksim *sim, uint32_t index) {
    checksim_check *check = &sim->checks[index];
    if (check->times_back == 0) check->back_day = sim->day;
    check->times_back++;
    sim->report.back++;
    testfit_sure(checkfigures_back(sim->rows, CHECKSIM_CHECKS, index + 1u, index % CHECKSIM_CORNERS) == CHECKFIGURES_APPLIED);
}

static checkrule_answer ask(checksim *sim, uint32_t index, checksim_slip slip) {
    checkrule_figures figures;
    checkrule_facts facts = facts_of(sim, index, slip);
    checkrule_answer answer;
    put_totals(sim, index);
    figures = figures_of(sim, index);
    answer = checkrule_next(&figures, &facts, &sim->plan.limits);
    if (answer.reason != CHECKRULE_NOT_THIS_STAGE) sim->checks[index].asked_runs = figures.runs;
    return answer;
}

void checksim_judge(checksim *sim, uint32_t index, checksim_slip slip) {
    checksim_check *check = &sim->checks[index];
    checkrule_state before = check->state;
    checkrule_answer next;
    if (before == CHECKRULE_REMOVED) return;
    next = ask(sim, index, slip);
    if (!next.moves) return;
    check->state = next.state;
    check->share = next.share;
    if (next.state == CHECKRULE_DRAWN) becomes_drawn(sim, index);
    if (before == CHECKRULE_DRAWN) comes_back(sim, index);
    checksim_note(sim, (uint64_t)index << CHECKSIM_NOTED_STATE_BITS | next.state);
}

void checksim_new_version(checksim *sim, uint32_t index) {
    checksim_check *check = &sim->checks[index];
    check->version++;
    check->first_day = sim->day;
    check->waited_ms = 0;
    check->runs = 0;
    check->catches = 0;
    check->false_alarms = 0;
    check->unsteady = 0;
    check->left_out = 0;
    check->asked_runs = 0;
    if (check->state != CHECKRULE_DRAWN) return;
    check->state = CHECKRULE_ALWAYS;
    check->share = CHECKRULE_EVERY_EDIT;
}
