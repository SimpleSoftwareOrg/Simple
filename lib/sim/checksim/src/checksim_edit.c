#include "lib/sim/checksim/src/checksim_internal.h"

enum { BUDGET_MS = 60000, OTHER_CORNERS = CHECKSIM_CORNERS - CHECKSIM_PLANTED, NOBODY = CHECKSIM_PLACES };

typedef struct edit_run {
    uint32_t corner;
    uint32_t made;
    uint32_t cries;
    uint32_t ran;
} edit_run;

static uint32_t corner_of(checksim *sim, uint32_t edit) {
    uint64_t one = simrng_below(&sim->world, OTHER_CORNERS);
    uint64_t other = simrng_below(&sim->world, OTHER_CORNERS);
    uint32_t place = edit % CHECKSIM_EDITS_BEFORE_GOOD;
    if (place < CHECKSIM_PLANTED) return place;
    return CHECKSIM_PLANTED + ((one < other ? one : other) & UINT32_MAX);
}

static uint32_t kind_made(checksim *sim, uint32_t corner, uint32_t edit) {
    uint64_t drawn = simrng_below(&sim->world, CHECKSIM_CERTAIN);
    if (sim->day == CHECKSIM_LATE_DAY && edit == CHECKSIM_LATE) return CHECKSIM_PLANTED_KIND;
    for (uint32_t kind = 0; kind < CHECKSIM_KINDS; kind++) {
        if (drawn < sim->kinds[corner][kind].chance) return kind;
        drawn -= sim->kinds[corner][kind].chance;
    }
    return CHECKSIM_KINDS;
}

static uint32_t place_that_cries(checksim *sim, uint32_t corner) {
    uint64_t drawn = simrng_below(&sim->world, CHECKSIM_CERTAIN);
    for (uint32_t place = 0; place < CHECKSIM_PLACES; place++) {
        uint32_t noise = sim->checks[checksim_index(corner, place)].noise;
        if (drawn < noise) return place;
        drawn -= noise;
    }
    return NOBODY;
}

static bool choose(checksim *sim, uint32_t corner) {
    const checkpick_question question = {
        .checks = sim->asked, .random = simrng_u64(&sim->draws), .count = CHECKSIM_PLACES, .budget_ms = BUDGET_MS};
    for (uint32_t place = 0; place < CHECKSIM_PLACES; place++) {
        uint32_t index = checksim_index(corner, place);
        const checksim_check *check = &sim->checks[index];
        sim->asked[place] = (checkpick_check){.number = index + 1u, .state = check->state, .share = check->share};
        sim->asked[place].expected_ms = check->wait_ms;
        sim->asked[place].is_protected = check->group != CHECKRULE_NO_GROUP;
    }
    return checkpick_choose(&question, &sim->answer);
}

static bool sees_a_fault(const checksim *sim, uint32_t corner, uint32_t place) {
    bool sees = false;
    for (uint32_t kind = 0; kind < CHECKSIM_KINDS; kind++) {
        const checksim_kind *row = &sim->kinds[corner][kind];
        sees = sees || (row->hidden != 0 && checksim_has(row->sees, place));
    }
    return sees;
}

static void count_cry(checksim *sim, uint32_t index) {
    sim->report.false_alarms++;
    if (index == CHECKSIM_UNSTEADY) sim->checks[index].unsteady++;
    else sim->checks[index].false_alarms++;
}

static void run_check(checksim *sim, edit_run *run, uint32_t place) {
    uint32_t index = checksim_index(run->corner, place);
    checksim_check *check = &sim->checks[index];
    bool catches = sees_a_fault(sim, run->corner, place);
    bool cries = !catches && run->cries == place;
    check->runs++;
    check->waited_ms += check->wait_ms;
    sim->report.waited_ms += check->wait_ms;
    run->ran |= 1u << place;
    if (catches) check->catches++;
    if (cries) count_cry(sim, index);
    if ((catches || cries) && check->state == CHECKRULE_DRAWN) checksim_judge(sim, index, (checksim_slip){.reds_drawn = 1});
}

static void run_picked(checksim *sim, edit_run *run) {
    for (uint32_t index = 0; index < CHECKSIM_PLACES; index++) {
        const checkpick_pick *pick = &sim->answer.picks[index];
        checksim_check *check = &sim->checks[checksim_index(run->corner, pick->row)];
        if (index < sim->answer.picked) {
            run_check(sim, run, pick->row);
        } else if (pick->reason != CHECKPICK_REMOVED) {
            check->left_out++;
            sim->report.left_out_ms += check->wait_ms;
        }
    }
}

static void take_out_found(checksim *sim, const edit_run *run) {
    for (uint32_t kind = 0; kind < CHECKSIM_KINDS; kind++) {
        checksim_kind *row = &sim->kinds[run->corner][kind];
        uint32_t now = kind == run->made ? 1u : 0u;
        if (row->hidden == 0 || (row->sees & run->ran) == 0) continue;
        sim->report.on_edit += now;
        sim->report.late += row->hidden - now;
        row->hidden = 0;
    }
}

void checksim_edit(checksim *sim, uint32_t edit) {
    edit_run run = {.corner = corner_of(sim, edit)};
    run.made = kind_made(sim, run.corner, edit);
    run.cries = place_that_cries(sim, run.corner);
    sim->report.edits++;
    if (run.made < CHECKSIM_KINDS) {
        sim->kinds[run.corner][run.made].hidden++;
        sim->report.made++;
    }
    if (!choose(sim, run.corner)) return;
    run_picked(sim, &run);
    take_out_found(sim, &run);
    checksim_note(sim, run.corner);
    checksim_note(sim, run.ran);
}
