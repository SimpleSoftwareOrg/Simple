#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/lake/straywork/straysys.h"

enum { TEST_PROCESSES = 32768 };

static uint32_t test_process[TEST_PROCESSES];

static void t_the_numbers_rise(ctest_t *test) {
    uint32_t count = 0;
    CHECK(test, straysys_processes(NULL, test_process, TEST_PROCESSES, &count));
    CHECK(test, count >= 1u);
    for (uint32_t index = 1; index < count; index++) {
        CHECK(test, test_process[index] > test_process[index - 1u]);
    }
}

static void t_a_full_table_is_refused(ctest_t *test) {
    uint32_t count = 7;
    CHECK(test, !straysys_processes(NULL, test_process, 0, &count));
    CHECK_EQ_U64(test, count, 0);
}

CTEST_SUITE("straysys", {"the_numbers_rise", t_the_numbers_rise}, {"a_full_table_is_refused", t_a_full_table_is_refused})
