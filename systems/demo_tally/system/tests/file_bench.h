#ifndef SYSTEMS_DEMO_TALLY_SYSTEM_TESTS_FILE_BENCH_H
#define SYSTEMS_DEMO_TALLY_SYSTEM_TESTS_FILE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"

enum { FILE_KINDS = 18, FILE_REFS = 32, FILE_INSTANCES = 4, FILE_AREA_BYTES = 4096 };

typedef struct file_plan {
    evplan plan;
    _Alignas(8) evplan_kind kinds[FILE_KINDS];
    _Alignas(8) evplan_ref refs[FILE_REFS];
    _Alignas(8) evplan_instance instances[FILE_INSTANCES];
} file_plan;

__attribute__((warn_unused_result)) bool file_bench_plan(file_plan *box, const ev_system *system);
__attribute__((warn_unused_result)) uint32_t file_bench_add_five(const evplan *plan, unsigned char *bytes);

#endif
