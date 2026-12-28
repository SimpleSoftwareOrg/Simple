#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_report/tests/supply_report_goods_random.h"

enum { BOOKS = 400, BYTES = 1024 };

static void t_random_books_cost_what_the_tool_says(ctest_t *test) {
    static uint8_t data[BYTES];
    uint64_t state = 88172645463325252u;
    uint32_t failed = 0;
    for (uint32_t book = 0; book < BOOKS; book++) {
        for (uint32_t index = 0; index < BYTES; index++) {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            data[index] = state & UINT8_MAX;
        }
        if (!goods_random_holds(data, sizeof data)) failed++;
    }
    CHECK(test, failed == 0u);
}

CTEST_SUITE("supply_report_goods_tool", {"random_books_cost_what_the_tool_says", t_random_books_cost_what_the_tool_says})
