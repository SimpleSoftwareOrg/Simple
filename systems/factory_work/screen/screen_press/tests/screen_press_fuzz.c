#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/factory_work/screen/screen_press/tests/press_bench.h"

enum { FUZZ_CONN = 5 };

static void require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t line = {.ptr = (const char *)data, .len = size};
    screen_count count;
    uint32_t emitted;
    if (size == 0u || size > UI_LINE_MAX) return 0;
    require(screen_press_bench_open());
    require(press_bench_line(FUZZ_CONN, line) == EVTEST_OK);
    emitted = evtest_output_count(press_bench_get());
    require(emitted <= 1u);
    require(press_bench_count(&count));
    require(count.presses == emitted);
    return 0;
}
