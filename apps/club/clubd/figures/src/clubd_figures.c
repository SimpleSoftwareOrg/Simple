#include "apps/club/clubd/figures/src/clubd_figures_internal.h"
#include "lib/base/core/narrow.h"

enum { MICROS_IN_MILLI = 1000 };

static const int64_t MICROS = 1000000;

bool clubd_figures_read(const clubd_figures_ask *ask, int64_t day) {
    return (ask->days_unread & timesums_day_bit(day)) == 0 && (ask->sums_known || ask->days_unread != 0);
}

static int64_t size_of(const clubd_figures_ask *ask, int64_t day) {
    const timesums_day *held = clubd_figures_read(ask, day) ? timesums_day_of(ask->sums, day) : NULL;
    return held == NULL || held->log_bytes == 0 || held->log_bytes > INT64_MAX ? SYSTEM_CARD_NOT_KNOWN : (int64_t)held->log_bytes;
}

static int64_t grown_on(const clubd_figures_ask *ask, int64_t day) {
    int64_t bytes = 0;
    const bool read = clubd_figures_read(ask, day - 1) && clubd_figures_read(ask, day);
    return read && timesums_grown(ask->sums, day, &bytes) ? bytes : SYSTEM_CARD_NOT_KNOWN;
}

static void take_life(clubd_figures *held, const timesums *sums) {
    const timesums_life *life = &sums->life;
    held->facts.since_utc = life->row.began_us > 0 ? life->row.began_us / MICROS : 0;
    held->facts.away_ms = life->known ? life->offline_us / MICROS_IN_MILLI : SYSTEM_CARD_NOT_KNOWN;
    held->facts.away_most_ms = life->killed && life->offline_us > 0 ? life->offline_us / MICROS_IN_MILLI : SYSTEM_CARD_NOT_KNOWN;
}

static void take_growth(clubd_figures *held, const clubd_figures_ask *ask, int64_t today) {
    held->facts.file_bytes = size_of(ask, today);
    held->facts.grown_bytes = grown_on(ask, today);
    for (uint32_t index = 0; index < SYSTEM_CARD_DAYS; index++) held->facts.days[index].grown_bytes = grown_on(ask, today - SYSTEM_CARD_DAYS + index);
}

static void begin(clubd_figures *held, const clubd_figures_ask *ask, int64_t today) {
    system_card_facts *facts = &held->facts;
    *facts = (system_card_facts){.alarms = ask->alarms, .day_began_utc = today * FIGURES_DAY_S, .away_ms = SYSTEM_CARD_NOT_KNOWN,
                                 .away_most_ms = SYSTEM_CARD_NOT_KNOWN, .typical_us = SYSTEM_CARD_NOT_KNOWN,
                                 .most_us = SYSTEM_CARD_NOT_KNOWN, .file_bytes = SYSTEM_CARD_NOT_KNOWN, .grown_bytes = SYSTEM_CARD_NOT_KNOWN,
                                 .unread_day = SYSTEM_CARD_NOT_KNOWN, .growth_usual_parts = WATCHRULES_GROWTH_USUAL_PARTS,
                                 .growth_begins_parts = WATCHRULES_GROWTH_BEGINS_PARTS, .sums_known = clubd_figures_read(ask, today)};
    for (uint32_t index = 0; index < SYSTEM_CARD_DAYS; index++) {
        facts->days[index] = (system_card_day){.day = core_clamp_i32(today - SYSTEM_CARD_DAYS + index), .count = SYSTEM_CARD_NOT_KNOWN,
                                               .most_us = SYSTEM_CARD_NOT_KNOWN, .grown_bytes = SYSTEM_CARD_NOT_KNOWN};
    }
}

static void take_unread(clubd_figures *held, const clubd_figures_ask *ask, int64_t today) {
    for (int64_t day = today; day >= today - SYSTEM_CARD_DAYS; day--) {
        if (ask->days_unread == 0 || clubd_figures_read(ask, day)) continue;
        held->facts.unread_day = day;
        held->facts.unread_count++;
    }
}

void clubd_figures_take(clubd_figures *held, const clubd_figures_ask *ask) {
    const int64_t today = ask->now_utc / FIGURES_DAY_S;
    begin(held, ask, today);
    if (ask->sums != NULL && ask->sums_known) take_life(held, ask->sums);
    take_unread(held, ask, today);
    if (ask->sums_known || ask->days_unread != 0) {
        take_growth(held, ask, today);
        clubd_figures_requests(held, ask, today);
    }
    clubd_figures_outside(held, ask);
    clubd_figures_tables(held, ask);
}
