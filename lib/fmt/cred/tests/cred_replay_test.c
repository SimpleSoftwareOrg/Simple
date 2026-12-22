#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void t_an_identity_with_the_name_of_a_secret(ctest_t *test) {
    static const uint8_t written[] = {0xF2, 1, 'A'};
    static const uint8_t template_bytes[] = {0xFF, 2, 15, 0, 1, 0, 'A'};
    CHECK_EQ_U64(test, (uint64_t)LLVMFuzzerTestOneInput(written, sizeof written), 0);
    CHECK_EQ_U64(test, (uint64_t)LLVMFuzzerTestOneInput(template_bytes, sizeof template_bytes), 0);
}

static void t_every_start_of_the_random_runs(ctest_t *test) {
    for (uint32_t choice = 0; choice <= UINT8_MAX; choice++) {
        const uint8_t input[] = {0xFF, (uint8_t)choice};
        CHECK_EQ_U64(test, (uint64_t)LLVMFuzzerTestOneInput(input, sizeof input), 0);
    }
}

CTEST_SUITE("cred_replay",
            {"an_identity_with_the_name_of_a_secret", t_an_identity_with_the_name_of_a_secret},
            {"every_start_of_the_random_runs", t_every_start_of_the_random_runs})
