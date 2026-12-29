#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_BENCH_ROWS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_BENCH_ROWS_H

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_bench.h"

void posting_bench_note_row(posting_bench *bench, const rawfile_record *record);
__attribute__((warn_unused_result)) endpoints_verdict posting_bench_accepted(const declare_row *row);

#endif
