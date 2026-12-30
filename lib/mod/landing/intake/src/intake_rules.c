#include <stddef.h>

#include "lib/mod/landing/intake/src/intake_part.h"

static bool goes_before(const intake_change *one, const intake_change *other) {
    if (one->seat_class != other->seat_class) return one->seat_class > other->seat_class;
    return one->seat < other->seat;
}

bool intake_is_among(const intake_book *book, const intake_change *row, uint32_t first) {
    uint32_t ahead = 0;
    if (row->seat == 0 || row->held_why != 0) return false;
    for (uint32_t index = 0; index < INTAKE_CHANGES && ahead < first; index++) {
        const intake_change *other = &book->changes[index];
        if (other->offer.project != row->offer.project || other->seat == 0 || other->held_why != 0) continue;
        if (goes_before(other, row)) ahead++;
    }
    return ahead < first;
}

static bool stays_unknown(const intake_book *book, const intake_change *row) {
    if (row->trial.failures < INTAKE_FAILURES_MOST) return false;
    return row->trial.others_answer != 0 && (row->seat == 0 || intake_is_among(book, row, 1));
}

uint8_t intake_wanted_hold(const intake_book *book, const intake_change *row) {
    intake_misses missing = intake_fits(row) ? intake_missing(row) : INTAKE_MISSES_NOTHING;
    if (stays_unknown(book, row)) return LANDING_HELD_NO_ANSWER;
    if (missing == INTAKE_MISSES_AN_OWNER) return LANDING_HELD_OWNER;
    return missing == INTAKE_MISSES_ANOTHER_READER ? LANDING_HELD_TWO_READERS : LANDING_HELD_NOT;
}

bool intake_owes(const intake_book *book, const intake_change *row) {
    if (row->offer.change == 0 || intake_is_open(book, row)) return false;
    if (row->goes.why != 0 || row->held_why != intake_wanted_hold(book, row)) return true;
    if (row->seat == 0) return intake_may_join(book, row);
    return row->seat_class != row->yes.class;
}

bool intake_asks_itself(const intake_book *book, const intake_change *row) {
    if (row->goes.why != 0) return false;
    if (intake_trial_counts(book, row)) return !intake_is_open(book, row) && !intake_fits(row);
    if (!intake_fits(row) || row->held_why == LANDING_HELD_NO_ANSWER) return true;
    return row->seat != 0 ? intake_is_among(book, row, INTAKE_AHEAD) : intake_missing(row) == INTAKE_MISSES_NOTHING;
}

uint32_t intake_wait_s(uint32_t failures) {
    uint32_t wait = INTAKE_WAIT_LEAST_S;
    for (uint32_t count = 1; count < failures && wait < INTAKE_WAIT_MOST_S; count++) wait += wait;
    return wait < INTAKE_WAIT_MOST_S ? wait : INTAKE_WAIT_MOST_S;
}

static uint32_t places_after(uint32_t change, uint32_t last) {
    return change - last - 1;
}

static const intake_change *next_in_turn(const intake_book *book, const intake_latest *latest) {
    const intake_change *next = NULL;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_change *row = &book->changes[index];
        if (row->offer.change == 0 || row->offer.project != latest->project || intake_asks_itself(book, row)) continue;
        if (next == NULL || places_after(row->offer.change, latest->asked_last) < places_after(next->offer.change, latest->asked_last)) next = row;
    }
    return next;
}

static bool is_its_turn(const intake_book *book, const intake_change *row) {
    const intake_latest *latest = intake_latest_of(book, row->offer.project);
    return latest->asks_all != 0 && next_in_turn(book, latest) == row;
}

static uint32_t left_of_wait(const intake_book *book, const intake_change *row, int64_t time_us) {
    const intake_latest *latest = intake_latest_of(book, row->offer.project);
    if (!intake_asks_itself(book, row)) return clockwake_left(latest->ask_s, intake_wait_s(latest->rounds), time_us);
    bool runs = row->trial.wanted != 0;
    if (runs && row->trial.wanted_on != latest->landing) return 0;
    return clockwake_left(row->trial.again_s, runs ? INTAKE_TRIAL_MOST_S : intake_wait_s(row->trial.failures), time_us);
}

static bool trial_is_due(const intake_book *book, const intake_change *row) {
    return row->offer.change != 0 && intake_landing_of(book, row) != 0 && (intake_asks_itself(book, row) || is_its_turn(book, row));
}

static bool time_is_known(int64_t time_us) {
    return time_us != INT64_MIN;
}

bool intake_wants_trial(const intake_book *book, const intake_change *row, int64_t time_us) {
    return time_is_known(time_us) && trial_is_due(book, row) && left_of_wait(book, row, time_us) == 0;
}

static clockwake_need need_of(const intake_book *book, const intake_change *row, int64_t time_us) {
    if (intake_owes(book, row)) return (clockwake_need){.seconds = 1};
    if (!trial_is_due(book, row)) return (clockwake_need){0};
    return clockwake_data(time_is_known(time_us) ? left_of_wait(book, row, time_us) : 0, time_is_known(time_us));
}

clockwake_need intake_need(const intake_book *book, int64_t time_us) {
    clockwake_need need = {0};
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        need = clockwake_least(need, need_of(book, &book->changes[index], time_us));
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
