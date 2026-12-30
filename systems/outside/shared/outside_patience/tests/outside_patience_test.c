#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/outside/shared/outside_patience/outside_patience.h"
#include "systems/outside/shared/outside_patience/tests/patiencefx.h"

enum { LONG_MS = 15000, OTHER = 7, ROUNDS = 100000 };

static const uint32_t MIX = 1664525u;

static void t_every_third_late_try_has_the_long_limit(ctest_t *test) {
    static const uint32_t limits[] = {5000, 5000, 15000, 5000, 5000, 15000, 5000};
    bool all = true;
    for (uint16_t operation = 0; operation < OUTSIDE_PATIENCE_OPERATIONS; operation++) {
        uint32_t late = 0;
        for (uint32_t index = 0; index < sizeof limits / sizeof limits[0]; index++) {
            all = outside_patience_ms(late, operation, LONG_MS) == limits[index] && all;
            late = outside_patience_after(late, operation, true);
        }
    }
    CHECK(test, all);
}

static void t_any_other_end_starts_the_count_again(ctest_t *test) {
    uint32_t late = outside_patience_after(0, 1, true);
    CHECK_EQ_U64(test, outside_patience_after(late, 1, false), 0u);
    late = outside_patience_after(late, 1, true);
    CHECK_EQ_U64(test, outside_patience_after(late, 1, false), 0u);
}

static void t_the_operations_do_not_count_for_each_other(ctest_t *test) {
    bool all = true;
    for (uint16_t operation = 0; operation < OUTSIDE_PATIENCE_OPERATIONS; operation++) {
        uint32_t late = outside_patience_after(0, operation, true);
        late = outside_patience_after(late, operation, true);
        for (uint16_t other = 0; other < OUTSIDE_PATIENCE_OPERATIONS; other++) {
            if (other == operation) continue;
            all = outside_patience_ms(late, other, LONG_MS) == OUTSIDE_PATIENCE_SHORT_MS && all;
            all = outside_patience_after(late, other, false) == late && all;
        }
        all = outside_patience_ms(late, operation, LONG_MS) == LONG_MS && all;
    }
    CHECK(test, all);
}

static void t_an_unknown_operation_and_a_shorter_limit_stay_as_they_are(ctest_t *test) {
    CHECK_EQ_U64(test, outside_patience_ms(0, OUTSIDE_PATIENCE_OPERATIONS, LONG_MS), LONG_MS);
    CHECK_EQ_U64(test, outside_patience_after(OTHER, OUTSIDE_PATIENCE_OPERATIONS, true), OTHER);
    CHECK_EQ_U64(test, outside_patience_ms(0, 1, OUTSIDE_PATIENCE_SHORT_MS - 1), OUTSIDE_PATIENCE_SHORT_MS - 1);
}

static void t_the_count_is_the_one_the_models_of_the_syncs_expect(ctest_t *test) {
    uint32_t late = 1;
    bool all = true;
    for (uint32_t round = 0; round < ROUNDS; round++) {
        uint16_t operation = (uint16_t)(round % OUTSIDE_PATIENCE_OPERATIONS);
        uint8_t outcome = (uint8_t)(round / OUTSIDE_PATIENCE_OPERATIONS % (OUTCALL_OUTCOME_MAX + 2u));
        late = late * MIX + round;
        all = outside_patience_ms(late, operation, LONG_MS) == patiencefx_limit(late, operation, LONG_MS) && all;
        all = outside_patience_after(late, operation, outcome == OUTCALL_OUTCOME_TIMEOUT) == patiencefx_next(late, operation, outcome) && all;
    }
    CHECK(test, all);
}

CTEST_SUITE("outside_patience",
            {"every_third_late_try_has_the_long_limit", t_every_third_late_try_has_the_long_limit},
            {"any_other_end_starts_the_count_again", t_any_other_end_starts_the_count_again},
            {"the_operations_do_not_count_for_each_other", t_the_operations_do_not_count_for_each_other},
            {"an_unknown_operation_and_a_shorter_limit_stay_as_they_are", t_an_unknown_operation_and_a_shorter_limit_stay_as_they_are},
            {"the_count_is_the_one_the_models_of_the_syncs_expect", t_the_count_is_the_one_the_models_of_the_syncs_expect})
