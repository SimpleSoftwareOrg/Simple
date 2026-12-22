#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_names/run_names.h"

static void t_numbers_are_plain_decimal(ctest_t *test) {
    char digits[RUN_NAMES_DIGITS_MAX];
    CHECK_EQ_U64(test, run_names_decimal(0u, digits), 1u);
    CHECK(test, memcmp(digits, "0", 1) == 0);
    CHECK_EQ_U64(test, run_names_decimal(1000u, digits), 4u);
    CHECK(test, memcmp(digits, "1000", 4) == 0);
    CHECK_EQ_U64(test, run_names_decimal(UINT64_MAX, digits), 20u);
    CHECK(test, memcmp(digits, "18446744073709551615", 20) == 0);
}

static void t_the_names_are_fixed(ctest_t *test) {
    CHECK_EQ_STR(test, run_names_docker, "docker");
    CHECK_EQ_STR(test, run_names_docker_kill, "docker-kill");
    CHECK_EQ_STR(test, run_names_work_dir, "runs");
}

CTEST_SUITE("run_names",
            {"numbers_are_plain_decimal", t_numbers_are_plain_decimal},
            {"the_names_are_fixed", t_the_names_are_fixed})
