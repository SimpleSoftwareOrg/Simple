#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_event_times/src/posting_event_times_internal.h"

static uint32_t posting_event_times_oldest_gone(const posting_event_times *times) {
    uint32_t oldest = 0;
    for (uint32_t index = 1; index < POSTING_EVENT_TIMES_GONE; index++) {
        if (times->gone[index].last_seq < times->gone[oldest].last_seq) oldest = index;
    }
    return oldest;
}

static void posting_event_times_raise_floor(posting_event_times *times, uint64_t last_seq) {
    if (times->has_floor != 0 && last_seq <= times->floor_seq) return;
    times->floor_seq = last_seq;
    times->has_floor = 1u;
}

static void posting_event_times_replace_oldest(posting_event_times *times, const posting_event_gone *grave) {
    uint32_t oldest = posting_event_times_oldest_gone(times);
    if (grave->last_seq <= times->gone[oldest].last_seq) {
        posting_event_times_raise_floor(times, grave->last_seq);
        return;
    }
    posting_event_times_raise_floor(times, times->gone[oldest].last_seq);
    times->gone[oldest] = *grave;
}

static void posting_event_times_bury(posting_event_times *times, const posting_event_gone *grave) {
    uint32_t index = posting_event_times_find_gone(times, grave->event_id);
    if (index < POSTING_EVENT_TIMES_GONE) {
        if (grave->last_seq > times->gone[index].last_seq) times->gone[index].last_seq = grave->last_seq;
        return;
    }
    if (times->gone_count < POSTING_EVENT_TIMES_GONE) {
        times->gone[times->gone_count] = *grave;
        times->gone_count += 1u;
        return;
    }
    posting_event_times_replace_oldest(times, grave);
}

static void posting_event_times_bury_row(posting_event_times *times, const posting_event_row *row) {
    posting_event_gone grave = {.last_seq = row->removed_seq};
    bool has_core = posting_event_times_holds(times, row->event_id, POSTING_EVENT_CORE);
    if (!has_core && row->has_removed == 0) return;
    if (has_core) grave.last_seq = row->fact_seq[POSTING_EVENT_CORE];
    memcpy(grave.event_id, row->event_id, POSTING_EVENT_TIMES_ID_BYTES);
    posting_event_times_bury(times, &grave);
}

static void posting_event_times_bury_fact(posting_event_times *times, const posting_event_fact *fact) {
    posting_event_gone grave = {.last_seq = fact->source_seq};
    memcpy(grave.event_id, fact->event_id, POSTING_EVENT_TIMES_ID_BYTES);
    posting_event_times_bury(times, &grave);
}

static bool posting_event_times_row_before(const posting_event_row *left, const posting_event_row *right) {
    if (left->end_utc != right->end_utc) return left->end_utc < right->end_utc;
    return memcmp(left->event_id, right->event_id, POSTING_EVENT_TIMES_ID_BYTES) < 0;
}

static uint32_t posting_event_times_first_of(const posting_event_times *times, posting_event_phase phase) {
    uint32_t first = POSTING_EVENT_TIMES_NONE;
    for (uint32_t index = 0; index < POSTING_EVENT_TIMES_ROWS; index++) {
        const posting_event_row *row = &times->rows[index];
        if (posting_event_times_row_phase(times, row) != phase) continue;
        if (first == POSTING_EVENT_TIMES_NONE || posting_event_times_row_before(row, &times->rows[first])) first = index;
    }
    return first;
}

static uint32_t posting_event_times_free_row(const posting_event_times *times) {
    for (uint32_t index = 0; index < POSTING_EVENT_TIMES_ROWS; index++) {
        if (times->rows[index].used == 0) return index;
    }
    return POSTING_EVENT_TIMES_NONE;
}

bool posting_event_times_fact_ends(const posting_event_times *times, const posting_event_fact *fact) {
    if (fact->kind == POSTING_EVENT_REMOVED) return true;
    return fact->kind == POSTING_EVENT_CORE && fact->end_utc < posting_event_times_now(times);
}

static uint32_t posting_event_times_make_room(posting_event_times *times, const posting_event_fact *fact) {
    uint32_t index = posting_event_times_free_row(times);
    bool ends = posting_event_times_fact_ends(times, fact);
    if (index < POSTING_EVENT_TIMES_ROWS) return index;
    index = posting_event_times_first_of(times, POSTING_EVENT_ENDED);
    if (ends && (index >= POSTING_EVENT_TIMES_ROWS || fact->end_utc <= times->rows[index].end_utc)) {
        posting_event_times_bury_fact(times, fact);
        return POSTING_EVENT_TIMES_NONE;
    }
    if (index >= POSTING_EVENT_TIMES_ROWS && fact->kind == POSTING_EVENT_CORE) {
        index = posting_event_times_first_of(times, POSTING_EVENT_UNKNOWN);
    }
    if (index < POSTING_EVENT_TIMES_ROWS) posting_event_times_bury_row(times, &times->rows[index]);
    else if (times->refused < UINT32_MAX) times->refused += 1u;
    return index;
}

static bool posting_event_times_dig_up(posting_event_times *times, const uint8_t *event_id, posting_event_gone *grave) {
    uint32_t index = posting_event_times_find_gone(times, event_id);
    if (index >= POSTING_EVENT_TIMES_GONE) return false;
    *grave = times->gone[index];
    times->gone_count -= 1u;
    times->gone[index] = times->gone[times->gone_count];
    memset(&times->gone[times->gone_count], 0, sizeof times->gone[0]);
    return true;
}

static void posting_event_times_start_row(posting_event_row *row, const uint8_t *event_id) {
    memset(row, 0, sizeof *row);
    memcpy(row->event_id, event_id, POSTING_EVENT_TIMES_ID_BYTES);
    row->used = 1u;
}

posting_event_row *posting_event_times_claim(posting_event_times *times, const posting_event_fact *fact) {
    posting_event_gone grave = {.last_seq = 0};
    bool was_gone = posting_event_times_dig_up(times, fact->event_id, &grave);
    uint32_t index = posting_event_times_make_room(times, fact);
    posting_event_row *row;
    if (index >= POSTING_EVENT_TIMES_ROWS) {
        if (was_gone) posting_event_times_bury(times, &grave);
        return NULL;
    }
    row = &times->rows[index];
    posting_event_times_start_row(row, fact->event_id);
    row->has_removed = was_gone ? 1u : 0u;
    row->removed_seq = grave.last_seq;
    return row;
}
