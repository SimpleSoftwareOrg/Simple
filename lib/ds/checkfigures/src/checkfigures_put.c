#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/src/checkfigures_internal.h"

static bool counts_fall(const checkfigures_row *row, const checkfigures_totals *totals) {
    return totals->runs < row->runs || totals->wait_ms < row->wait_ms || totals->processor_ms < row->processor_ms ||
           totals->wait_timed < row->wait_timed || totals->cpu_timed < row->cpu_timed;
}

static bool goes_on(const checkfigures_row *row, const checkfigures_totals *totals) {
    return row->version == totals->version && row->series == totals->series;
}

static uint32_t begins_at(const checkfigures_row *row, const checkfigures_totals *totals) {
    if (goes_on(row, totals)) return row->back_runs;
    return row->version == 0 ? 0 : totals->runs;
}

static checkfigures_row next_of(const checkfigures_row *row, const checkfigures_totals *totals) {
    checkfigures_row next = *row;
    next.version = totals->version;
    next.processor_ms = totals->processor_ms;
    next.wait_ms = totals->wait_ms;
    next.runs = totals->runs;
    next.reds = totals->reds;
    next.catches = totals->catches;
    next.false_alarms = totals->false_alarms;
    next.unsteady = totals->unsteady;
    next.left_out = totals->left_out;
    next.first_day = totals->first_day;
    next.last_day = totals->last_day;
    next.wait_timed = totals->wait_timed;
    next.cpu_timed = totals->cpu_timed;
    next.series = totals->series;
    next.back_runs = begins_at(row, totals);
    return next;
}

checkfigures_rc checkfigures_put(checkfigures_row *rows, uint32_t capacity, const checkfigures_totals *totals) {
    checkfigures_row before;
    checkfigures_row next;
    uint32_t slot;
    if (totals->check == 0 || totals->version == 0) return CHECKFIGURES_INCOMPLETE;
    slot = checkfigures_slot_or_new(rows, capacity, totals->check, totals->corner);
    if (slot == CHECKFIGURES_NONE) return CHECKFIGURES_FULL;
    before = rows[slot];
    next = next_of(&before, totals);
    if (memcmp(&before, &next, sizeof next) == 0) return CHECKFIGURES_REPEATED;
    if (next.series < before.series) return CHECKFIGURES_OLD_SERIES;
    if (goes_on(&before, totals) && counts_fall(&before, totals)) return CHECKFIGURES_SMALLER;
    rows[slot] = next;
    return before.version == 0 || before.version == next.version ? CHECKFIGURES_APPLIED : CHECKFIGURES_NEW_VERSION;
}

checkfigures_rc checkfigures_miss(checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner) {
    uint32_t slot;
    if (check == 0) return CHECKFIGURES_INCOMPLETE;
    slot = checkfigures_slot_or_new(rows, capacity, check, corner);
    if (slot == CHECKFIGURES_NONE) return CHECKFIGURES_FULL;
    if (rows[slot].misses < UINT32_MAX) rows[slot].misses++;
    return CHECKFIGURES_APPLIED;
}

checkfigures_rc checkfigures_back(checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner) {
    uint32_t slot = checkfigures_slot(rows, capacity, check, corner);
    if (slot == CHECKFIGURES_NONE) return CHECKFIGURES_NO_SUCH_ROW;
    rows[slot].back_runs = rows[slot].runs;
    return CHECKFIGURES_APPLIED;
}
