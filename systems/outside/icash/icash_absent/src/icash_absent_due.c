#include "systems/outside/icash/icash_absent/icash_absent.h"

uint32_t icash_absent_count(const icash_absent *table, uint32_t receipt) {
    const icash_absent_row *row = icash_absent_of(table, receipt);
    return row == NULL ? 0u : row->count;
}

bool icash_absent_due(const icash_absent *table, uint32_t receipt, int64_t seconds) {
    const icash_absent_row *row = icash_absent_of(table, receipt);
    if (row == NULL || row->count < ICASH_ABSENT_ANSWERS - 1u || row->first_utc <= 0) return false;
    return seconds >= row->last_utc && seconds - row->first_utc >= ICASH_ABSENT_SPAN_S;
}
