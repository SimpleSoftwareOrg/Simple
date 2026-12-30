#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

static uint32_t index_of(const faultbook *book, uint64_t kind, uint32_t project) {
    uint32_t index = 0;
    while (index < book->sweep_count && (book->sweeps[index].kind != kind || book->sweeps[index].project != project)) index++;
    return index;
}

const faultbook_sweep *faultbook_find_sweep(const faultbook *book, uint64_t kind, uint32_t project) {
    uint32_t index = index_of(book, kind, project);
    return index == book->sweep_count ? NULL : &book->sweeps[index];
}

bool faultbook_has_room_to_sweep(const faultbook *book, const faultbook_fault *row, uint64_t kind) {
    faultbook_member first = faultbook_first_of(book, kind);
    uint32_t wanted = 0;
    if (first.fault == 0) return true;
    if (faultbook_find_sweep(book, kind, row->project) == NULL) wanted++;
    if (first.project != row->project && faultbook_find_sweep(book, kind, first.project) == NULL) wanted++;
    return book->sweep_count + wanted <= FAULTBOOK_SWEEPS;
}

static bool want(faultbook *book, const faultbook_fault *row, uint32_t project) {
    uint32_t index = index_of(book, row->kind, project);
    faultbook_sweep *sweep = &book->sweeps[index];
    if (index == book->sweep_count) {
        book->sweep_count++;
        *sweep = (faultbook_sweep){.kind = row->kind, .second = row->fault, .project = project, .state = FAULTBOOK_SWEEP_WANTED};
        return true;
    }
    if (project != row->project || sweep->state == FAULTBOOK_SWEEP_WANTED || sweep->state == FAULTBOOK_SWEEP_OUT) return false;
    sweep->second = row->fault;
    if (sweep->state == FAULTBOOK_SWEEP_LOST) return false;
    sweep->state = FAULTBOOK_SWEEP_WANTED;
    return true;
}

faultbook_rc faultbook_want_sweeps(faultbook *book, const faultbook_fault *row) {
    faultbook_member first = faultbook_first_of(book, row->kind);
    bool here;
    bool there;
    if (first.fault == row->fault) return FAULTBOOK_YES;
    here = want(book, row, row->project);
    there = first.project != row->project && want(book, row, first.project);
    return here || there ? FAULTBOOK_ASKS_FOR_A_SWEEP : FAULTBOOK_YES;
}

static const faultbook_fault *latest_of(const faultbook *book, uint64_t kind, uint64_t first, uint32_t project) {
    const faultbook_fault *latest = NULL;
    for (uint32_t index = 0; index < book->count; index++) {
        const faultbook_fault *row = &book->faults[index];
        if (!faultbook_counts_for(row, kind) || row->fault == first || (project != 0 && row->project != project)) continue;
        if (latest == NULL || row->joined > latest->joined) latest = row;
    }
    return latest;
}

static bool pair_up(const faultbook *book, const faultbook_sweep *sweep, faultbook_ask *ask) {
    faultbook_member first = faultbook_first_of(book, sweep->kind);
    const faultbook_fault *second = faultbook_find(book, sweep->second);
    if (second == NULL || !faultbook_counts_for(second, sweep->kind) || second->fault == first.fault) {
        second = latest_of(book, sweep->kind, first.fault, 0);
    }
    if (second != NULL && first.project != sweep->project && second->project != sweep->project) {
        second = latest_of(book, sweep->kind, first.fault, sweep->project);
    }
    if (second == NULL) return false;
    *ask = (faultbook_ask){.kind = sweep->kind, .round = sweep->round + 1u, .project = sweep->project};
    ask->pair[0] = first;
    ask->pair[1] = faultbook_member_of(second);
    return true;
}

static bool is_due(const faultbook *book, const faultbook_sweep *sweep, uint64_t now_us, faultbook_ask *ask) {
    bool day_over = now_us >= sweep->asked_us && now_us - sweep->asked_us >= FAULTBOOK_DAY_US;
    bool due = sweep->state == FAULTBOOK_SWEEP_WANTED || (sweep->state == FAULTBOOK_SWEEP_LOST && day_over);
    return due && pair_up(book, sweep, ask);
}

bool faultbook_next_to_sweep(const faultbook *book, uint64_t now_us, faultbook_ask *ask) {
    for (uint32_t index = 0; index < book->sweep_count; index++) {
        if (is_due(book, &book->sweeps[index], now_us, ask)) return true;
    }
    return false;
}

faultbook_rc faultbook_ask_sweep(faultbook *book, const faultbook_fact *fact) {
    uint32_t index = index_of(book, fact->kind, fact->project);
    faultbook_sweep *sweep = &book->sweeps[index];
    faultbook_ask ask;
    if (index == book->sweep_count || !is_due(book, sweep, fact->now_us, &ask)) return FAULTBOOK_NO_SWEEP_WANTED;
    sweep->second = ask.pair[1].fault;
    sweep->round = ask.round;
    sweep->asked_us = fact->now_us;
    sweep->state = FAULTBOOK_SWEEP_OUT;
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_end_sweep(faultbook *book, const faultbook_fact *fact) {
    uint32_t index = index_of(book, fact->kind, fact->project);
    if (index == book->sweep_count || book->sweeps[index].state != FAULTBOOK_SWEEP_OUT) return FAULTBOOK_NO_SWEEP_OUT;
    book->sweeps[index].state = fact->what == FAULTBOOK_SWEEP_NOT_TAKEN ? FAULTBOOK_SWEEP_LOST : FAULTBOOK_SWEEP_OVER;
    return FAULTBOOK_YES;
}
