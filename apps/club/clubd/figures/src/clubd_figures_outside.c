#include "apps/club/clubd/figures/src/clubd_figures_internal.h"

enum { MICROS_IN_MILLI = 1000, TILL_LATE_S = 2700, SIGN_IN_LATE_S = 10800, WEBSITE_LATE_S = 1800, CARDS_LATE_S = 5400 };

static const int64_t late_after_s[SYSTEM_CARD_SERVICES] = {
    [OUTSIDE_STATUS_ICASH] = TILL_LATE_S, [OUTSIDE_STATUS_ACCESS] = SIGN_IN_LATE_S, [OUTSIDE_STATUS_D1] = WEBSITE_LATE_S,
    [OUTSIDE_STATUS_VIVA] = CARDS_LATE_S};

_Static_assert((int)SYSTEM_CARD_SERVICES == (int)OUTSIDE_STATUS_ADAPTERS, "the page names each service there is");

static void take_waits(clubd_figures *held, const clubd_figures_ask *ask) {
    const int64_t hour_now = ask->now_utc / FIGURES_HOUR_S;
    const int64_t first = ask->now_utc / FIGURES_DAY_S * (FIGURES_DAY_S / FIGURES_HOUR_S);
    for (int64_t number = first; number <= hour_now; number++) {
        const timesums_hour *hour = timesums_hour_of(ask->sums, number);
        if (hour == NULL) continue;
        held->facts.outside_day_ms += (int64_t)(hour->outside_us / MICROS_IN_MILLI);
        if (hour->worst_wait_us / MICROS_IN_MILLI > held->facts.outside_worst_ms) held->facts.outside_worst_ms = hour->worst_wait_us / MICROS_IN_MILLI;
        if (number == hour_now) held->facts.outside_hour_ms = (int64_t)(hour->outside_us / MICROS_IN_MILLI);
    }
}

static system_card_answer answer_of(const outside_status_adapter *adapter, int64_t silent_s, int64_t late_s) {
    if (adapter->started_s == 0 && adapter->last_ok_s == 0 && adapter->last_failure_s == 0) return SYSTEM_CARD_NOT_YET;
    if (silent_s > late_s) return SYSTEM_CARD_LATE;
    if (adapter->last_failure_s > adapter->last_ok_s) return SYSTEM_CARD_REFUSED;
    return adapter->last_ok_s > 0 ? SYSTEM_CARD_ANSWERED : SYSTEM_CARD_NOT_YET;
}

static void take_service(clubd_figures *held, const clubd_figures_ask *ask, uint32_t place) {
    const outside_status_adapter *adapter = &ask->outside->adapters[place];
    const int64_t heard = adapter->last_ok_s > 0 ? adapter->last_ok_s : held->facts.since_utc;
    int64_t silent_s = heard > 0 ? ask->now_utc - heard : SYSTEM_CARD_NOT_KNOWN;
    if (heard > ask->now_utc) silent_s = 0;
    held->facts.services[place] = (system_card_service){.answered_utc = adapter->last_ok_s, .silent_s = silent_s,
                                                        .answer = answer_of(adapter, silent_s, late_after_s[place])};
}

void clubd_figures_outside(clubd_figures *held, const clubd_figures_ask *ask) {
    if (held->facts.sums_known) take_waits(held, ask);
    for (uint32_t place = 0; place < SYSTEM_CARD_SERVICES; place++) {
        held->facts.services[place] = (system_card_service){.silent_s = SYSTEM_CARD_NOT_KNOWN, .answer = SYSTEM_CARD_UNKNOWN};
        if (ask->outside != NULL) take_service(held, ask, place);
    }
}
