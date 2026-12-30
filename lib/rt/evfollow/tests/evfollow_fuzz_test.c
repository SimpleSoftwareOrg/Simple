#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evfollow/tests/evfollow_fuzz_model.h"

enum { FUZZ_RUNS = 2000, FUZZ_BYTES = 200, COMMIT = 0, TEAR = 1, CUT = 2, POLL = 3, NO_STOP = 1, OTHER = 0, SAME = 1 };

static uint64_t g_state;

static uint8_t next_number(void) {
    g_state = g_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (g_state >> 56) & 0xFFu;
}

static void t_a_replaced_group_of_the_same_size_is_said(ctest_t *test) {
    static const uint8_t steps[] = {COMMIT, 0, 9, COMMIT, 0, 9, POLL, NO_STOP, CUT, OTHER, COMMIT, 0, 9,
                                    POLL,   NO_STOP, POLL, NO_STOP};
    CHECK(test, evfollow_fuzz_run(steps, sizeof steps));
}

static void t_a_replaced_group_is_said_when_more_follow(ctest_t *test) {
    static const uint8_t steps[] = {COMMIT, 0, 9, POLL, NO_STOP, CUT, OTHER, COMMIT, 0, 9, COMMIT, 1, 4,
                                    TEAR,   7, POLL, NO_STOP, POLL, NO_STOP};
    CHECK(test, evfollow_fuzz_run(steps, sizeof steps));
}

static void t_the_same_group_again_goes_on(ctest_t *test) {
    static const uint8_t steps[] = {COMMIT, 0, 9, POLL, NO_STOP, CUT, SAME, COMMIT, 0, 9, COMMIT, 1, 4, POLL, NO_STOP};
    CHECK(test, evfollow_fuzz_run(steps, sizeof steps));
}

static void t_random_turns_agree_with_the_model(ctest_t *test) {
    uint8_t steps[FUZZ_BYTES];
    uint32_t run;
    uint32_t index;
    g_state = 0x1572157215721572ULL;
    for (run = 0; run < FUZZ_RUNS; run++) {
        for (index = 0; index < FUZZ_BYTES; index++) steps[index] = next_number();
        CHECK(test, evfollow_fuzz_run(steps, sizeof steps));
    }
}

CTEST_SUITE("evfollow_fuzz",
            {"a_replaced_group_of_the_same_size_is_said", t_a_replaced_group_of_the_same_size_is_said},
            {"a_replaced_group_is_said_when_more_follow", t_a_replaced_group_is_said_when_more_follow},
            {"the_same_group_again_goes_on", t_the_same_group_again_goes_on},
            {"random_turns_agree_with_the_model", t_random_turns_agree_with_the_model})
