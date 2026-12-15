#include <string.h>

#include "systems/outside/icash/icash_absent/icash_absent.h"

static uint32_t place_of(const icash_absent *table, uint32_t receipt) {
    uint32_t place = 0;
    while (place < ICASH_ABSENT_CAP && table->rows[place].receipt != receipt) place++;
    return place;
}

const icash_absent_row *icash_absent_of(const icash_absent *table, uint32_t receipt) {
    uint32_t place = table == NULL || receipt == 0 ? ICASH_ABSENT_CAP : place_of(table, receipt);
    return place < ICASH_ABSENT_CAP ? &table->rows[place] : NULL;
}

static icash_absent_row *row_of(icash_absent *table, uint32_t receipt) {
    uint32_t place = receipt == 0 ? ICASH_ABSENT_CAP : place_of(table, receipt);
    return place < ICASH_ABSENT_CAP ? &table->rows[place] : NULL;
}

static uint32_t spare_place(icash_absent *table) {
    uint32_t place = place_of(table, 0);
    for (uint32_t index = 0; index < ICASH_ABSENT_CAP && place >= ICASH_ABSENT_CAP; index++) {
        if (table->rows[index].count == 0) place = index;
    }
    if (place < ICASH_ABSENT_CAP) return place;
    place = table->next % ICASH_ABSENT_CAP;
    table->next = (place + 1u) % ICASH_ABSENT_CAP;
    return place;
}

void icash_absent_track(icash_absent *table, uint32_t receipt) {
    if (receipt == 0 || row_of(table, receipt) != NULL) return;
    table->rows[spare_place(table)] = (icash_absent_row){.receipt = receipt};
}

void icash_absent_drop(icash_absent *table, uint32_t receipt) {
    icash_absent_row *row = row_of(table, receipt);
    if (row != NULL) memset(row, 0, sizeof *row);
}

void icash_absent_clear(icash_absent *table, uint32_t receipt) {
    icash_absent_row *row = row_of(table, receipt);
    if (row != NULL) *row = (icash_absent_row){.receipt = receipt, .puts = row->puts};
}

void icash_absent_give_up(icash_absent *table, uint32_t receipt) {
    icash_absent_row *row = row_of(table, receipt);
    if (row != NULL) row->puts = ICASH_ABSENT_GIVEN_UP;
}

void icash_absent_note(icash_absent *table, uint32_t receipt, int64_t seconds) {
    icash_absent_row *row = row_of(table, receipt);
    if (row == NULL) return;
    if (icash_absent_due(table, receipt, seconds) && row->puts < ICASH_ABSENT_PUTS) row->puts++;
    if (row->count < UINT16_MAX) row->count++;
    if (seconds <= 0) return;
    if (row->first_utc == 0 || seconds < row->last_utc) row->first_utc = seconds;
    row->last_utc = seconds;
}
