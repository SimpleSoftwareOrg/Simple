#ifndef SYSTEMS_ACCESS_WORK_ACCESS_VIEW_TESTS_ACCESS_VIEW_FUZZ_MODEL_H
#define SYSTEMS_ACCESS_WORK_ACCESS_VIEW_TESTS_ACCESS_VIEW_FUZZ_MODEL_H

#include <stdint.h>

#include "systems/access/work/access_view/tests/access_view_bench.h"

typedef struct access_view_fuzz_taken {
    uint32_t count;
    uint64_t act[ACCESS_VIEW_TAKEN_MOST];
    uint64_t ref[ACCESS_VIEW_TAKEN_MOST];
    uint32_t by_person[ACCESS_VIEW_TAKEN_MOST];
} access_view_fuzz_taken;

typedef struct access_view_fuzz_query {
    uint16_t tool;
    uint32_t person;
    uint8_t caller;
    uint64_t after;
} access_view_fuzz_query;

__attribute__((warn_unused_result)) core_str_t access_view_fuzz_model_render(const access_view_fuzz_query *query, const access_view_fuzz_taken *taken);

#endif
