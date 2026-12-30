#include <string.h>

#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "systems/resilience/watch/outside/src/outside_part.h"

static bool rule_name_valid(const char set[RESILIENCE_SET_BYTES]) {
    resilience_outside_seen probe;
    memset(&probe, 0, sizeof probe);
    memcpy(probe.set, set, RESILIENCE_SET_BYTES);
    probe.outcome = RESILIENCE_OUTSIDE_OPEN;
    return resilience_outside_seen_sound(&probe);
}

bool outside_state_init(outside_state *state, const outside_rule *rules, uint32_t count) {
    if (state == NULL || count > OUTSIDE_MAX_SETS || (count > 0 && rules == NULL)) return false;
    memset(state, 0, sizeof *state);
    for (uint32_t index = 0; index < count; index++) {
        outside_row *row = &state->book.rows[index];
        if (!rule_name_valid(rules[index].set)) return false;
        if (outside_find(&state->book, rules[index].set) != NULL) return false;
        memcpy(row->set, rules[index].set, RESILIENCE_SET_BYTES);
        row->copy_limit_s = rules[index].copy_limit_s > 0 ? rules[index].copy_limit_s : OUTSIDE_COPY_LIMIT_S;
        row->restore_limit_s = rules[index].restore_limit_s > 0 ? rules[index].restore_limit_s : OUTSIDE_RESTORE_LIMIT_S;
        row->oldest_limit_s = rules[index].oldest_limit_s;
        row->used = 1;
        row->configured = 1;
    }
    return true;
}

const outside_row *outside_find(const outside_book *book, const char set[RESILIENCE_SET_BYTES]) {
    if (book == NULL) return NULL;
    for (uint32_t index = 0; index < OUTSIDE_MAX_ROWS; index++) {
        const outside_row *row = &book->rows[index];
        if (row->used != 0 && memcmp(row->set, set, RESILIENCE_SET_BYTES) == 0) return row;
    }
    return NULL;
}

outside_row *outside_find_mut(outside_book *book, const char set[RESILIENCE_SET_BYTES]) {
    for (uint32_t index = 0; index < OUTSIDE_MAX_ROWS; index++) {
        outside_row *row = &book->rows[index];
        if (row->used != 0 && memcmp(row->set, set, RESILIENCE_SET_BYTES) == 0) return row;
    }
    return NULL;
}

outside_row *outside_alloc_row(outside_book *book, const char set[RESILIENCE_SET_BYTES]) {
    outside_row *found = outside_find_mut(book, set);
    if (found != NULL) return found;
    for (uint32_t index = 0; index < OUTSIDE_MAX_ROWS; index++) {
        outside_row *row = &book->rows[index];
        if (row->used != 0) continue;
        memset(row, 0, sizeof *row);
        memcpy(row->set, set, RESILIENCE_SET_BYTES);
        row->used = 1;
        return row;
    }
    return NULL;
}

bool outside_elapsed_at_least(int64_t now_us, int64_t ref_us, uint32_t limit_s) {
    int64_t limit_us = (int64_t)limit_s * OUTSIDE_MICROS_PER_S;
    if (now_us < 0 || ref_us < 0 || now_us <= ref_us) return false;
    return now_us - ref_us >= limit_us;
}

static uint32_t clamp_seconds(int64_t secs) {
    uint32_t result = 0;
    int64_t left = secs;
    if (secs <= 0) return 1u;
    if (secs >= UINT32_MAX) return UINT32_MAX;
    for (uint32_t bit = 2147483648u; bit > 0; bit /= 2u) {
        if (left < bit) continue;
        left -= bit;
        result += bit;
    }
    return result;
}

uint32_t outside_seconds_until(int64_t now_us, int64_t ref_us, uint32_t limit_s) {
    int64_t limit_us = (int64_t)limit_s * OUTSIDE_MICROS_PER_S;
    int64_t spent;
    int64_t left;
    if (now_us < 0 || ref_us < 0) return 0;
    if (now_us <= ref_us) return limit_s == 0 ? 1u : limit_s;
    spent = now_us - ref_us;
    if (spent >= limit_us) return 1u;
    left = limit_us - spent;
    return clamp_seconds((left + OUTSIDE_MICROS_PER_S - 1) / OUTSIDE_MICROS_PER_S);
}

bool outside_smaller_than_nine_tenths(uint64_t bytes, uint64_t peak) {
    uint64_t tenth = peak / 10u;
    uint64_t rem = peak % 10u;
    uint64_t whole = tenth * 9u + (rem * 9u) / 10u;
    uint64_t extra = (rem * 9u) % 10u;
    if (bytes < whole) return true;
    return extra != 0 && bytes == whole;
}

static bool peak_should_replace(const outside_peak *peak, uint64_t bytes, int64_t taken_us) {
    int64_t day = taken_us / OUTSIDE_MICROS_PER_S / OUTSIDE_DAY_S;
    int64_t slot_day = peak->taken_us / OUTSIDE_MICROS_PER_S / OUTSIDE_DAY_S;
    if (day > slot_day) return true;
    if (day < slot_day) return false;
    if (bytes > peak->bytes) return true;
    return bytes == peak->bytes && taken_us > peak->taken_us;
}

void outside_peak_put(outside_row *row, uint64_t bytes, int64_t taken_us) {
    int64_t day;
    outside_peak *peak;
    if (taken_us <= 0) return;
    day = taken_us / OUTSIDE_MICROS_PER_S / OUTSIDE_DAY_S;
    peak = &row->peaks[day % OUTSIDE_PEAKS];
    if (peak->taken_us == 0 || outside_elapsed_at_least(taken_us, peak->taken_us, OUTSIDE_SMALLER_WINDOW_S)) {
        peak->bytes = bytes;
        peak->taken_us = taken_us;
        return;
    }
    if (peak_should_replace(peak, bytes, taken_us)) {
        peak->bytes = bytes;
        peak->taken_us = taken_us;
    }
}

void outside_peak_prune(outside_row *row, int64_t now_us) {
    for (uint32_t index = 0; index < OUTSIDE_PEAKS; index++) {
        outside_peak *peak = &row->peaks[index];
        if (peak->taken_us == 0) continue;
        if (outside_elapsed_at_least(now_us, peak->taken_us, OUTSIDE_SMALLER_WINDOW_S)) {
            peak->bytes = 0;
            peak->taken_us = 0;
        }
    }
}

uint64_t outside_peak_max(const outside_row *row, int64_t now_us) {
    uint64_t best = 0;
    for (uint32_t index = 0; index < OUTSIDE_PEAKS; index++) {
        const outside_peak *peak = &row->peaks[index];
        if (peak->taken_us == 0) continue;
        if (outside_elapsed_at_least(now_us, peak->taken_us, OUTSIDE_SMALLER_WINDOW_S)) continue;
        if (peak->bytes > best) best = peak->bytes;
    }
    return best;
}

bool outside_is_open(const outside_row *row) {
    return row != NULL && row->configured != 0 && row->seen != 0 && row->outcome == RESILIENCE_OUTSIDE_OPEN;
}

static bool copy_restore_fresh(const outside_row *row, int64_t now_us) {
    if (row->outcome != RESILIENCE_OUTSIDE_OK || row->taken_us <= 0) return false;
    if (row->equal != RESILIENCE_RESTORE_EQUAL || row->equal_us <= 0) return false;
    if (outside_elapsed_at_least(now_us, row->taken_us, row->copy_limit_s)) return false;
    return !outside_elapsed_at_least(now_us, row->equal_us, row->restore_limit_s);
}

bool outside_is_good(const outside_book *book, const outside_row *row, int64_t now_us) {
    if (book == NULL || row == NULL || row->configured == 0 || row->seen == 0) return false;
    if (!copy_restore_fresh(row, now_us)) return false;
    if (outside_want_slot(book, row, OUTSIDE_SLOT_SMALLER, now_us).active) return false;
    return !outside_want_slot(book, row, OUTSIDE_SLOT_HISTORY_SHORT, now_us).active;
}
