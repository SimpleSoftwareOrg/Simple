#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/src/checkfigures_internal.h"

static bool costs_fall(const checkfigures_row *row, const checkfigures_totals *totals) {
    return totals->processor_ms < row->processor_ms || totals->wait_ms < row->wait_ms || totals->left_out < row->left_out ||
           totals->last_day < row->last_day;
}

static bool results_fall(const checkfigures_row *row, const checkfigures_totals *totals) {
    return totals->runs < row->runs || totals->reds < row->reds || totals->catches < row->catches ||
           totals->false_alarms < row->false_alarms || totals->unsteady < row->unsteady;
}

static checkfigures_row next_of(const checkfigures_row *row, const checkfigures_totals *totals) {
    return (checkfigures_row){.check = row->check,
                              .version = totals->version,
                              .processor_ms = totals->processor_ms,
                              .wait_ms = totals->wait_ms,
                              .corner = row->corner,
                              .runs = totals->runs,
                              .reds = totals->reds,
                              .catches = totals->catches,
                              .false_alarms = totals->false_alarms,
                              .unsteady = totals->unsteady,
                              .left_out = totals->left_out,
                              .first_day = totals->first_day,
                              .last_day = totals->last_day,
                              .misses = row->misses,
                              .back_runs = row->version == totals->version ? row->back_runs : 0,
                              .first_link = row->first_link,
                              .next_link = row->next_link};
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
    if (before.version == next.version && (results_fall(&before, totals) || costs_fall(&before, totals))) return CHECKFIGURES_SMALLER;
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
