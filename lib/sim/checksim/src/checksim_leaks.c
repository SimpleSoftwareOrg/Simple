#include "lib/sim/checksim/src/checksim_internal.h"
#include "lib/sim/testfit/testfit.h"

enum { DAYS_TO_REPAIR = 5, PROJECT = 1 };

static uint64_t now_us(const checksim *sim) {
    return sim->day * FAULTBOOK_DAY_US;
}

static faultbook_rc tell(checksim *sim, uint32_t number, faultbook_what what) {
    const checksim_leak *leak = &sim->leaks[number - 1u];
    const faultbook_fact fact = {.what = what,
                                 .fault = number,
                                 .kind = leak->corner * CHECKSIM_KINDS + leak->kind + 1u,
                                 .writer = leak->corner + 1u,
                                 .answered = number,
                                 .check = checksim_index(leak->corner, CHECKSIM_GUARD_PLACE) + 1u,
                                 .now_us = now_us(sim),
                                 .item = {.seq = number, .cluster = 1, .epoch = 1},
                                 .project = PROJECT,
                                 .seen = FAULTBOOK_SEEN_IN_PRODUCTION,
                                 .answer = FAULTBOOK_LINE_IN_A_TEST};
    return faultbook_apply(&sim->book, &fact);
}

static void sweep(checksim *sim, uint32_t number) {
    faultbook_ask ask;
    if (!faultbook_next_to_sweep(&sim->book, now_us(sim), &ask)) return;
    if (tell(sim, number, FAULTBOOK_SWEEP_ASKED) != FAULTBOOK_YES) return;
    if (tell(sim, number, FAULTBOOK_SWEEP_FINISHED) == FAULTBOOK_YES) sim->report.sweeps++;
}

static void open_fault(checksim *sim, uint32_t number) {
    if (tell(sim, number, FAULTBOOK_OPENED) != FAULTBOOK_YES) return;
    if (tell(sim, number, FAULTBOOK_KIND_NAMED) == FAULTBOOK_ASKS_FOR_A_SWEEP) sweep(sim, number);
}

static void set_guard(checksim *sim, const checksim_leak *leak) {
    checksim_kind *kind = &sim->kinds[leak->corner][leak->kind];
    if (checksim_has(kind->sees, CHECKSIM_GUARD_PLACE)) return;
    kind->sees |= 1u << CHECKSIM_GUARD_PLACE;
    checksim_new_version(sim, checksim_index(leak->corner, CHECKSIM_GUARD_PLACE));
}

static void close_fault(checksim *sim, uint32_t number) {
    static const faultbook_what steps[] = {FAULTBOOK_ANSWER_CHOSEN, FAULTBOOK_PROVEN, FAULTBOOK_ITEM_GOES_TO_LANDING, FAULTBOOK_ITEM_WAITS};
    for (uint32_t index = 0; index < sizeof steps / sizeof steps[0]; index++) testfit_sure(tell(sim, number, steps[index]) == FAULTBOOK_YES);
    set_guard(sim, &sim->leaks[number - 1u]);
    if (tell(sim, number, FAULTBOOK_ASKED_TO_CLOSE) == FAULTBOOK_YES) sim->report.closed++;
}

void checksim_leaks_today(checksim *sim) {
    for (uint32_t number = 1; number <= sim->leak_count; number++) {
        uint32_t day = sim->leaks[number - 1u].day;
        if (day == sim->day) open_fault(sim, number);
        if (day + DAYS_TO_REPAIR == sim->day) close_fault(sim, number);
    }
}
