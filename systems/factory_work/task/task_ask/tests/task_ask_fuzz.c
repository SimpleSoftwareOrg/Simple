#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/factory_work/task/task_keep/tests/task_bench.h"

static void require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t args = {.ptr = (const char *)data, .len = size};
    uint32_t asked;
    if (size > TASK_BENCH_ARGS_MAX) return 0;
    require(task_bench_open());
    require(task_bench_call(TASK_TOOL_ADD, 1, args) == EVTEST_OK);
    asked = task_bench_count(TASK_ASKED);
    require(asked <= 1u);
    require(task_bench_count(TASK_CALL_REPLY) == 1u);
    require(task_bench_count(TASK_CREATED) + task_bench_count(TASK_REFUSED) == asked);
    return 0;
}
