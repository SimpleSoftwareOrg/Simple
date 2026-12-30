#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/shared/posting_event_times/src/posting_event_times_internal.h"

enum { POSTING_EVENT_TIMES_LEAP_YEAR_DAYS = 366 };

static const int64_t POSTING_EVENT_TIMES_LEAP_US = (int64_t)POSTING_EVENT_TIMES_LEAP_YEAR_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

static const uint8_t posting_event_times_bits[POSTING_EVENT_TIMES_KINDS] = {1u, 2u, 4u, 8u, 16u, 32u};

uint32_t posting_event_times_find_row(const posting_event_times *times, const uint8_t *event_id) {
    for (uint32_t index = 0; index < POSTING_EVENT_TIMES_ROWS; index++) {
        const posting_event_row *row = &times->rows[index];
        if (row->used != 0 && memcmp(row->event_id, event_id, POSTING_EVENT_TIMES_ID_BYTES) == 0) return index;
    }
    return POSTING_EVENT_TIMES_NONE;
}

uint32_t posting_event_times_find_gone(const posting_event_times *times, const uint8_t *event_id) {
    uint32_t count = times->gone_count < POSTING_EVENT_TIMES_GONE ? times->gone_count : POSTING_EVENT_TIMES_GONE;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(times->gone[index].event_id, event_id, POSTING_EVENT_TIMES_ID_BYTES) == 0) return index;
    }
    return POSTING_EVENT_TIMES_NONE;
}

static bool posting_event_times_leaps(const posting_event_times *times, int64_t time_us) {
    if (times->has_newest == 0 || times->newest_us < POSTING_EVENT_TIMES_LEAP_US) return false;
    return time_us - times->newest_us > POSTING_EVENT_TIMES_LEAP_US;
}

static void posting_event_times_set_newest(posting_event_times *times, int64_t time_us) {
    times->newest_us = time_us;
    times->leap_us = 0;
    times->has_newest = 1u;
}

static void posting_event_times_leap(posting_event_times *times, int64_t time_us) {
    if (times->leap_us == time_us) return;
    if (times->leap_us == 0) {
        times->leap_us = time_us;
        return;
    }
    posting_event_times_set_newest(times, times->leap_us < time_us ? times->leap_us : time_us);
}

void posting_event_times_see(posting_event_times *times, int64_t time_us) {
    if (times->has_newest != 0 && time_us <= times->newest_us) return;
    if (posting_event_times_leaps(times, time_us)) posting_event_times_leap(times, time_us);
    else posting_event_times_set_newest(times, time_us);
}

void posting_event_times_tick(posting_event_times *times, int64_t time_us) {
    if (time_us == INT64_MIN || time_us == 0) return;
    if (posting_event_times_leaps(times, time_us)) posting_event_times_leap(times, time_us);
    else posting_event_times_set_newest(times, time_us);
}

bool posting_event_times_is_late(const posting_event_times *times, int64_t time_us) {
    return times->has_newest != 0 && time_us < times->newest_us;
}

int64_t posting_event_times_now(const posting_event_times *times) {
    int64_t seconds = times->newest_us / CORE_MICROS_PER_SECOND;
    if (times->has_newest == 0) return INT64_MIN;
    return times->newest_us % CORE_MICROS_PER_SECOND < 0 ? seconds - 1 : seconds;
}

static bool posting_event_times_row_has(const posting_event_row *row, posting_event_fact_kind kind) {
    return (uint32_t)kind < POSTING_EVENT_TIMES_KINDS && (row->held & posting_event_times_bits[kind]) != 0;
}

posting_event_phase posting_event_times_row_phase(const posting_event_times *times, const posting_event_row *row) {
    if (posting_event_times_row_has(row, POSTING_EVENT_CORE)) {
        return row->end_utc < posting_event_times_now(times) ? POSTING_EVENT_ENDED : POSTING_EVENT_UPCOMING;
    }
    return row->has_removed != 0 && row->held == 0 ? POSTING_EVENT_ENDED : POSTING_EVENT_UNKNOWN;
}

posting_event_phase posting_event_times_phase(const posting_event_times *times, const uint8_t *event_id) {
    uint32_t index = posting_event_times_find_row(times, event_id);
    if (index < POSTING_EVENT_TIMES_ROWS) return posting_event_times_row_phase(times, &times->rows[index]);
    if (posting_event_times_find_gone(times, event_id) < POSTING_EVENT_TIMES_GONE) return POSTING_EVENT_ENDED;
    return POSTING_EVENT_UNKNOWN;
}

bool posting_event_times_end(const posting_event_times *times, const uint8_t *event_id, int64_t *end_utc) {
    uint32_t index = posting_event_times_find_row(times, event_id);
    if (index >= POSTING_EVENT_TIMES_ROWS) return false;
    if (!posting_event_times_row_has(&times->rows[index], POSTING_EVENT_CORE)) return false;
    *end_utc = times->rows[index].end_utc;
    return true;
}

bool posting_event_times_holds(const posting_event_times *times, const uint8_t *event_id, posting_event_fact_kind kind) {
    uint32_t index = posting_event_times_find_row(times, event_id);
    return index < POSTING_EVENT_TIMES_ROWS && posting_event_times_row_has(&times->rows[index], kind);
}

bool posting_event_times_removed(const posting_event_times *times, const uint8_t *event_id) {
    uint32_t index = posting_event_times_find_row(times, event_id);
    if (index >= POSTING_EVENT_TIMES_ROWS || times->rows[index].has_removed == 0) return false;
    return !posting_event_times_row_has(&times->rows[index], POSTING_EVENT_CORE);
}

static bool posting_event_times_row_news(const posting_event_row *row, const posting_event_fact *fact) {
    posting_event_fact_kind kind = fact->kind == POSTING_EVENT_REMOVED ? POSTING_EVENT_CORE : fact->kind;
    if (row->has_removed != 0 && fact->source_seq < row->removed_seq) return false;
    return !posting_event_times_row_has(row, kind) || fact->source_seq >= row->fact_seq[kind];
}

static bool posting_event_times_absent_news(const posting_event_times *times, const posting_event_fact *fact) {
    uint32_t index = posting_event_times_find_gone(times, fact->event_id);
    if (index >= POSTING_EVENT_TIMES_GONE) return times->has_floor == 0 || fact->source_seq >= times->floor_seq;
    if (fact->kind != POSTING_EVENT_CORE && fact->kind != POSTING_EVENT_REMOVED) return false;
    return fact->source_seq >= times->gone[index].last_seq;
}

bool posting_event_times_is_news(const posting_event_times *times, const posting_event_fact *fact) {
    uint32_t index = posting_event_times_find_row(times, fact->event_id);
    if ((uint32_t)fact->kind > POSTING_EVENT_REMOVED) return false;
    if (index < POSTING_EVENT_TIMES_ROWS) return posting_event_times_row_news(&times->rows[index], fact);
    return posting_event_times_absent_news(times, fact);
}

static bool posting_event_times_remove(posting_event_row *row, uint64_t source_seq) {
    if (row->has_removed != 0 && source_seq < row->removed_seq) return false;
    row->has_removed = 1u;
    row->removed_seq = source_seq;
    for (uint32_t kind = 0; kind < POSTING_EVENT_TIMES_KINDS; kind++) {
        if ((row->held & posting_event_times_bits[kind]) == 0 || row->fact_seq[kind] > source_seq) continue;
        row->held = (row->held ^ posting_event_times_bits[kind]) & UINT8_MAX;
        row->fact_seq[kind] = 0;
    }
    if (!posting_event_times_row_has(row, POSTING_EVENT_CORE)) row->end_utc = 0;
    return true;
}

static bool posting_event_times_put(posting_event_row *row, const posting_event_fact *fact) {
    if (fact->kind == POSTING_EVENT_REMOVED) return posting_event_times_remove(row, fact->source_seq);
    if (!posting_event_times_row_news(row, fact)) return false;
    row->fact_seq[fact->kind] = fact->source_seq;
    row->held |= posting_event_times_bits[fact->kind];
    if (fact->kind == POSTING_EVENT_CORE) row->end_utc = fact->end_utc;
    return true;
}

bool posting_event_times_take(posting_event_times *times, const posting_event_fact *fact) {
    uint32_t index = posting_event_times_find_row(times, fact->event_id);
    posting_event_row *row;
    if ((uint32_t)fact->kind > POSTING_EVENT_REMOVED) return false;
    posting_event_times_see(times, fact->time_us);
    if (fact->source_seq > times->highest_seq) times->highest_seq = fact->source_seq;
    if (index < POSTING_EVENT_TIMES_ROWS) return posting_event_times_put(&times->rows[index], fact);
    if (!posting_event_times_absent_news(times, fact)) return false;
    row = posting_event_times_claim(times, fact);
    return row != NULL ? posting_event_times_put(row, fact) : posting_event_times_fact_ends(times, fact);
}
