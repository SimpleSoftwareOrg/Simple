#include <stddef.h>

#include "lib/mod/landing/intake/src/intake_part.h"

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

uint8_t intake_wanted_hold(const intake_change *row) {
    intake_misses missing = intake_fits(row) ? intake_missing(row) : INTAKE_MISSES_NOTHING;
    if (missing == INTAKE_MISSES_AN_OWNER) return LANDING_HELD_OWNER;
    return missing == INTAKE_MISSES_ANOTHER_READER ? LANDING_HELD_TWO_READERS : LANDING_HELD_NOT;
}

bool intake_may_land(const intake_book *book, uint32_t change) {
    const intake_change *row = intake_find(book, change);
    if (row == NULL || row->seat == 0 || row->goes.why != 0 || row->held_why != 0) return false;
    return !intake_is_open(book, row) && intake_may_join(book, row);
}

bool intake_owes(const intake_book *book, const intake_change *row) {
    if (row->offer.change == 0 || intake_is_open(book, row)) return false;
    if (row->goes.why != 0 || row->held_why != intake_wanted_hold(row)) return true;
    if (row->seat == 0) return intake_may_join(book, row);
    return row->seat_class != row->yes.class;
}

static bool misses_a_trial(const intake_book *book, const intake_change *row) {
    if (row->goes.why != 0) return false;
    if (intake_trial_counts(book, row)) return !intake_fits(row) && !intake_is_open(book, row);
    return !intake_fits(row) || row->seat != 0 || intake_missing(row) == INTAKE_MISSES_NOTHING;
}

uint32_t intake_wait_s(uint32_t failures) {
    uint32_t wait = INTAKE_WAIT_LEAST_S;
    for (uint32_t count = 1; count < failures && wait < INTAKE_WAIT_MOST_S; count++) wait += wait;
    return wait < INTAKE_WAIT_MOST_S ? wait : INTAKE_WAIT_MOST_S;
}

static uint32_t left_of_wait(const intake_book *book, const intake_change *row, int64_t time_us) {
    bool runs = row->trial.wanted != 0;
    if (runs && row->trial.wanted_on != intake_landing_of(book, row)) return 0;
    return clockwake_left(row->trial.again_s, runs ? INTAKE_TRIAL_MOST_S : intake_wait_s(row->trial.failures), time_us);
}

static bool trial_is_due(const intake_book *book, const intake_change *row) {
    return row->offer.change != 0 && intake_landing_of(book, row) != 0 && misses_a_trial(book, row);
}

bool intake_wants_trial(const intake_book *book, const intake_change *row, int64_t time_us) {
    return trial_is_due(book, row) && left_of_wait(book, row, time_us) == 0;
}

clockwake_need intake_need(const intake_book *book, int64_t time_us) {
    clockwake_need need = {0};
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_change *row = &book->changes[index];
        bool owes = intake_owes(book, row);
        if (!owes && !trial_is_due(book, row)) continue;
        uint32_t left = owes ? 0 : left_of_wait(book, row, time_us);
        clockwake_need own = left == 0 ? (clockwake_need){.seconds = 1} : clockwake_data(left, true);
        need = clockwake_least(need, own);
    }
    return need;
}

static clockwake_need need_of_view(const ev_view *view, int64_t time_us) {
    const intake_book *book = intake_read_book(view);
    return book == NULL ? (clockwake_need){0} : intake_need(book, time_us);
}

const clockwake_probe intake_clock_probe = {
    .selector = "landing.intake", .wake_offset = offsetof(intake_state, book.wake_s), .need = need_of_view,
};
