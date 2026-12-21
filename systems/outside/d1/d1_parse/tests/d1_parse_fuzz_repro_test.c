#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_model.h"

static void t_d1_parse_fuzz_repro_raw_content_input(ctest_t *test) {
    static const uint8_t crash[] = {0xa1, 0xa1, 0xa0, 0x04};
    fuzz_raw_case(crash, sizeof crash);
    CHECK(test, true);
}

CTEST_SUITE("d1_parse_fuzz_repro", {"raw_content_input_does_not_abort", t_d1_parse_fuzz_repro_raw_content_input})
