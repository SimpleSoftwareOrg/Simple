#include "lib/sim/checksim/checksim.h"

#include <string.h>

#include "lib/sim/checksim/src/checksim_internal.h"

enum { DAYS_A_WEEK = 7, NEW_CORNERS = 80 };

static const uint64_t digest_start = 14695981039346656037u;
static const uint64_t digest_factor = 1099511628211u;

void checksim_note(checksim *sim, uint64_t value) {
    sim->report.digest = (sim->report.digest ^ value) * digest_factor;
}

void checksim_init(checksim *sim, const checksim_plan *plan) {
    simrng_t random;
    simrng_t layout;
    memset(sim, 0, sizeof *sim);
    sim->plan = *plan;
    sim->stage = CHECKRULE_RECORD;
    sim->report.digest = digest_start;
    simrng_seed(&random, plan->seed);
    simrng_split(&random, 0, &layout);
    simrng_split(&random, 1, &sim->world);
    simrng_seed(&sim->draws, plan->draws);
    checksim_lay(sim, &layout);
}

static void move_stage(checksim *sim, checkrule_stage asked) {
    if (asked == CHECKRULE_SWITCH && sim->plan.everything) return;
    if (checkrule_stage_may_follow(sim->stage, asked, sim->day - 1u, &sim->plan.limits)) sim->stage = asked;
}

static void repair_noise(checksim *sim) {
    for (uint32_t index = CHECKSIM_CORNERS; index < checksim_index(0, CHECKSIM_NEW_PLACE); index++) sim->checks[index].noise = 0;
}

static void add_new_checks(checksim *sim) {
    for (uint32_t corner = NEW_CORNERS; corner < CHECKSIM_CORNERS; corner++) {
        checksim_check *check = &sim->checks[checksim_index(corner, CHECKSIM_NEW_PLACE)];
        check->state = CHECKRULE_TRIAL;
        check->first_day = sim->day;
    }
}

static void morning(checksim *sim) {
    sim->day++;
    if (sim->day == CHECKSIM_REPAIR_DAY) {
        move_stage(sim, CHECKRULE_REPAIR);
        repair_noise(sim);
    }
    if (sim->day == CHECKSIM_ADD_DAY) {
        move_stage(sim, CHECKRULE_ADD);
        add_new_checks(sim);
    }
    if (sim->day == CHECKSIM_SWITCH_DAY) move_stage(sim, CHECKRULE_SWITCH);
    if (sim->day % DAYS_A_WEEK == 1 && sim->day != 1) checksim_new_version(sim, CHECKSIM_WEEKLY);
    checksim_leaks_today(sim);
}

void checksim_day(checksim *sim) {
    morning(sim);
    for (uint32_t edit = 0; edit < CHECKSIM_EDITS; edit++) {
        checksim_edit(sim, edit);
        if ((edit + 1u) % CHECKSIM_EDITS_BEFORE_GOOD == 0) checksim_good(sim);
    }
    for (uint32_t index = 0; index < CHECKSIM_CHECKS; index++) checksim_judge(sim, index, (checksim_slip){0});
}

void checksim_year(checksim *sim, const checksim_plan *plan) {
    checksim_init(sim, plan);
    while (sim->day < CHECKSIM_DAYS) checksim_day(sim);
}
