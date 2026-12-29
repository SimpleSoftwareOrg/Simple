#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_bench_rows.h"

static bool is_declared_row(const rawfile_record *record) {
    const uint16_t kind = record->head.kind;
    const bool is_row_kind = kind == EDITORIAL_DECLARE_ROW || kind == CHANNELS_DECLARE_ROW || kind == ASSIST_DECLARE_ROW;
    return is_row_kind && record->head.len >= sizeof(declare_row);
}

void posting_bench_note_row(posting_bench *bench, const rawfile_record *record) {
    if (bench->leaves_rows_open || !is_declared_row(record) || bench->declared_count == POSTING_BENCH_DECLARED_MAX) return;
    memcpy(&bench->declared[bench->declared_count], record->payload, sizeof(declare_row));
    bench->declared_count++;
}

endpoints_verdict posting_bench_accepted(const declare_row *row) {
    endpoints_verdict verdict = {.address = row->address, .row_kind = row->row_kind, .verdict = ENDPOINTS_ACCEPTED,
                                 .row = row->row, .generation = 1u};
    memcpy(verdict.hash, row->hash, sizeof verdict.hash);
    return verdict;
}
