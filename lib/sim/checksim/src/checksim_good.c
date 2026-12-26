#include "lib/sim/checksim/src/checksim_internal.h"

enum { DAYS_IN_PRODUCTION = 10 };

static bool runs_before_good(const checksim_check *check) {
    return check->state != CHECKRULE_REMOVED;
}

static void slip(checksim *sim, uint32_t index) {
    if (sim->checks[index].state == CHECKRULE_DRAWN) checksim_judge(sim, index, (checksim_slip){.reds_before_good = 1});
}

static void leak(checksim *sim, uint32_t corner, uint32_t kind) {
    sim->report.in_production++;
    if (sim->leak_count == CHECKSIM_LEAKS) return;
    sim->leaks[sim->leak_count] = (checksim_leak){.corner = corner, .kind = kind, .day = sim->day + DAYS_IN_PRODUCTION};
    sim->leak_count++;
}

static uint32_t places_in(const checksim *sim, uint32_t corner, bool that_run) {
    uint32_t mask = 0;
    for (uint32_t place = 0; place < CHECKSIM_PLACES; place++) {
        const checksim_check *check = &sim->checks[checksim_index(corner, place)];
        bool counts = that_run ? runs_before_good(check) : check->state != CHECKRULE_REMOVED;
        if (counts) mask |= 1u << place;
    }
    return mask;
}

static void judge_kind(checksim *sim, uint32_t corner, uint32_t kind) {
    checksim_kind *row = &sim->kinds[corner][kind];
    uint32_t red = row->sees & places_in(sim, corner, true);
    uint32_t could = row->sees & places_in(sim, corner, false);
    if (red != 0) sim->report.late += row->hidden;
    else if (could != 0) sim->report.passed_unseen += row->hidden;
    for (uint32_t place = 0; place < CHECKSIM_PLACES; place++) {
        if (checksim_has(red, place)) slip(sim, checksim_index(corner, place));
    }
    for (; row->hidden != 0; row->hidden--) {
        if (could == 0) leak(sim, corner, kind);
    }
}

static void cry(checksim *sim, uint32_t index) {
    if (sim->checks[index].noise == 0 || simrng_below(&sim->world, CHECKSIM_CERTAIN) >= sim->checks[index].noise) return;
    if (runs_before_good(&sim->checks[index])) slip(sim, index);
}

void checksim_good(checksim *sim) {
    for (uint32_t corner = 0; corner < CHECKSIM_CORNERS; corner++) {
        for (uint32_t kind = 0; kind < CHECKSIM_KINDS; kind++) {
            if (sim->kinds[corner][kind].hidden != 0) judge_kind(sim, corner, kind);
        }
    }
    for (uint32_t index = 0; index < CHECKSIM_CHECKS; index++) cry(sim, index);
}
