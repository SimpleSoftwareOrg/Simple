#include <stddef.h>

#include "lib/view/landing/landing_seats.h"

const intake_change *intake_find(const intake_book *book, uint32_t change) {
    for (uint32_t index = 0; index < INTAKE_CHANGES && change != 0; index++) {
        if (book->changes[index].offer.change == change) return &book->changes[index];
    }
    return NULL;
}

const intake_latest *intake_latest_of(const intake_book *book, uint32_t project) {
    for (uint32_t index = 0; index < INTAKE_PROJECTS && project != 0; index++) {
        if (book->projects[index].project == project) return &book->projects[index];
    }
    return NULL;
}

bool intake_is_open(const intake_book *book, const intake_change *row) {
    const intake_latest *latest = intake_latest_of(book, row->offer.project);
    return latest != NULL && latest->open != 0;
}

uint32_t intake_landing_of(const intake_book *book, const intake_change *row) {
    const intake_latest *latest = intake_latest_of(book, row->offer.project);
    return latest == NULL ? 0 : latest->landing;
}

const intake_past *intake_find_past(const intake_book *book, uint32_t change) {
    const intake_past *newest = NULL;
    for (uint32_t index = 0; index < INTAKE_PAST && change != 0; index++) {
        const intake_past *past = &book->past[index];
        if (past->offer.change != change) continue;
        if (newest == NULL || past->stamp > newest->stamp) newest = past;
    }
    return newest;
}

static intake_misses missing_beside_an_owner(const intake_yes *yes) {
    uint32_t needed = yes->owner == INTAKE_AUTHOR_OWNS ? INTAKE_READERS : 1;
    if (yes->owner == INTAKE_NO_OWNER) return INTAKE_MISSES_AN_OWNER;
    return yes->reader_count >= needed ? INTAKE_MISSES_NOTHING : INTAKE_MISSES_ANOTHER_READER;
}

intake_misses intake_missing(const intake_change *row) {
    const intake_yes *yes = &row->yes;
    if (row->trial.protected == LANDING_GUARD_NOBODY || row->trial.protected == LANDING_GUARD_JUDGE) {
        return yes->reader_count != 0 ? INTAKE_MISSES_NOTHING : INTAKE_MISSES_A_READER;
    }
    if (row->trial.protected == LANDING_GUARD_TWO_READERS) {
        return yes->reader_count >= INTAKE_READERS ? INTAKE_MISSES_NOTHING : INTAKE_MISSES_ANOTHER_READER;
    }
    return missing_beside_an_owner(yes);
}

bool intake_trial_counts(const intake_book *book, const intake_change *row) {
    return row->trial.result != 0 && row->trial.tried_on == intake_landing_of(book, row);
}

bool intake_fits(const intake_change *row) {
    return row->trial.result == LANDING_FITTED_FITS;
}

bool intake_may_join(const intake_book *book, const intake_change *row) {
    return intake_fits(row) && intake_trial_counts(book, row) && intake_missing(row) == INTAKE_MISSES_NOTHING;
}

bool intake_may_land(const intake_book *book, uint32_t change) {
    const intake_change *row = intake_find(book, change);
    if (row == NULL || row->seat == 0 || row->goes.why != 0 || row->held_why != 0) return false;
    return !intake_is_open(book, row) && intake_may_join(book, row);
}

static bool may_rest(const intake_book *book, const intake_change *row) {
    if (!intake_fits(row)) return false;
    return intake_trial_counts(book, row) || (row->seat == 0 && intake_missing(row) != INTAKE_MISSES_NOTHING);
}

uint32_t intake_unanswered(const intake_book *book, uint32_t project) {
    uint32_t most = 0;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_change *row = &book->changes[index];
        if (row->offer.change == 0 || row->offer.project != project || row->trial.others_answer != 0 || may_rest(book, row)) continue;
        if (row->trial.failures > most) most = row->trial.failures;
    }
    return most;
}

bool intake_is_silent(const intake_book *book, uint32_t project) {
    return intake_unanswered(book, project) >= INTAKE_FAILURES_MOST;
}
