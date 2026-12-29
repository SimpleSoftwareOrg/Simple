#include "systems/demo_tally/system/tests/file_bench.h"

#include "lib/rt/evstep/evstep.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

bool file_bench_plan(file_plan *box, const ev_system *system) {
    const ev_system *systems[] = {system};
    ev_application application = {.name = "bench", .systems = systems, .system_count = 1};
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = box->kinds, .kind_cap = FILE_KINDS, .refs = box->refs, .ref_cap = FILE_REFS,
                                   .instances = box->instances, .instance_cap = FILE_INSTANCES}};
    evwire_report report;
    return evplan_build(&box->plan, &args, &report) == EVPLAN_OK;
}

uint32_t file_bench_add_five(const evplan *plan, unsigned char *bytes) {
    evstep_engine engine = {.plan = plan, .check_states = true};
    evstep_area area = {.bytes = bytes, .used = 0, .cap = FILE_AREA_BYTES};
    counts_add add = {.ticket = 1, .counter = 3, .amount = 5};
    counts_added added = {.ticket = 1, .counter = 3, .total = 5};
    evstep_call_args call = {.system = 0, .instance = 0, .payload = (const unsigned char *)&add,
                             .head = {.len = sizeof add, .kind = COUNTS_ADD, .seq = 1, .time_us = 100}};
    ev_head head = {.len = sizeof added, .kind = COUNTS_ADDED, .seq = 2, .time_us = 100};
    evstep_result result;
    if (evstep_call(&engine, &call, &area, &result) != EVSTEP_DONE || result.records != 1) return 0;
    evstep_fold(plan, 0, &head, (const unsigned char *)&added);
    return area.used;
}
