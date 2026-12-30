#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/scorebook/tests/scorebook_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { LEFT = 1, RIGHT = 2, PAIRS = 1000, SEED = 1104, IN_TEN = 7, DIFFERENT = 4 };

typedef struct scorebook_pair {
    uint64_t count;
    uint64_t hits;
} scorebook_pair;

static scorebook_difference green(ctest_t *test, scorebook_pair left, scorebook_pair right) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_fill(LEFT, left.count, left.hits));
    CHECK(test, scorebook_kit_fill(RIGHT, right.count, right.hits));
    return scorebook_kit_compare(LEFT, RIGHT, SCOREBOOK_GREEN_AT_ONCE, 0);
}

static void t_thirty_pieces_are_needed(ctest_t *test) {
    scorebook_share share;
    CHECK_EQ_U64(test, green(test, (scorebook_pair){29, 29}, (scorebook_pair){40, 0}), SCOREBOOK_TOO_FEW);
    share = scorebook_kit_look(LEFT, SCOREBOOK_GREEN_AT_ONCE, 0);
    CHECK(test, !share.enough);
    CHECK_EQ_U64(test, share.pieces, 29);
    CHECK_EQ_U64(test, share.share_ppm, 0);
    CHECK_EQ_U64(test, share.range.high_ppm, 0);
    CHECK_EQ_U64(test, scorebook_kit_compare(RIGHT, LEFT, SCOREBOOK_GREEN_AT_ONCE, 0), SCOREBOOK_TOO_FEW);
    CHECK_EQ_U64(test, green(test, (scorebook_pair){30, 30}, (scorebook_pair){40, 0}), SCOREBOOK_BETTER);
    CHECK(test, scorebook_kit_look(LEFT, SCOREBOOK_GREEN_AT_ONCE, 0).enough);
}

static void t_better_only_when_the_ranges_do_not_touch(ctest_t *test) {
    CHECK_EQ_U64(test, green(test, (scorebook_pair){64, 62}, (scorebook_pair){64, 51}), SCOREBOOK_BETTER);
    CHECK_EQ_U64(test, green(test, (scorebook_pair){64, 51}, (scorebook_pair){64, 62}), SCOREBOOK_WORSE);
    CHECK_EQ_U64(test, green(test, (scorebook_pair){64, 61}, (scorebook_pair){64, 51}), SCOREBOOK_NO_DIFFERENCE_SEEN);
    CHECK_EQ_U64(test, green(test, (scorebook_pair){36, 20}, (scorebook_pair){53, 14}), SCOREBOOK_NO_DIFFERENCE_SEEN);
    CHECK_EQ_U64(test, scorebook_kit_look(LEFT, SCOREBOOK_GREEN_AT_ONCE, 0).range.low_ppm, 395808);
    CHECK_EQ_U64(test, scorebook_kit_look(RIGHT, SCOREBOOK_GREEN_AT_ONCE, 0).range.high_ppm, 395808);
    CHECK_EQ_U64(test, scorebook_kit_compare(RIGHT, LEFT, SCOREBOOK_GREEN_AT_ONCE, 0), SCOREBOOK_NO_DIFFERENCE_SEEN);
    CHECK_EQ_U64(test, scorebook_kit_compare(LEFT, RIGHT + 1, SCOREBOOK_GREEN_AT_ONCE, 0), SCOREBOOK_TOO_FEW);
}

static void work_ended(ctest_t *test, uint32_t model, int64_t day) {
    CHECK(test, scorebook_kit_fill(model, SCOREBOOK_PIECES, SCOREBOOK_PIECES));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_GIVEN_UP, model, 30, day));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, model, SCOREBOOK_PIECES, day));
}

static void t_the_same_work_only_younger_is_not_worse(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    work_ended(test, LEFT, 21);
    work_ended(test, RIGHT, 1);
    CHECK_EQ_U64(test, scorebook_kit_compare(LEFT, RIGHT, SCOREBOOK_ACCEPTED, 30), SCOREBOOK_TOO_FEW);
    CHECK_EQ_U64(test, scorebook_kit_compare(LEFT, RIGHT, SCOREBOOK_ACCEPTED, 36), SCOREBOOK_NO_DIFFERENCE_SEEN);
}

static void invent(simrng_t *random, uint32_t model) {
    for (uint64_t item = 1; item <= SCOREBOOK_PIECES; item++) {
        (void)scorebook_kit_tell(SCOREBOOK_TRIED, model, item, 0);
        (void)scorebook_kit_tell(simrng_below(random, 10) < IN_TEN ? SCOREBOOK_CHECK_GREEN : SCOREBOOK_CHECK_RED, model, item, 0);
    }
}

static void t_two_equal_models_are_not_different(ctest_t *test) {
    simrng_t random;
    uint32_t different = 0;
    simrng_seed(&random, SEED);
    for (uint32_t pair = 0; pair < PAIRS; pair++) {
        scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
        invent(&random, LEFT);
        invent(&random, RIGHT);
        different += scorebook_kit_compare(LEFT, RIGHT, SCOREBOOK_GREEN_AT_ONCE, 0) == SCOREBOOK_NO_DIFFERENCE_SEEN ? 0u : 1u;
    }
    CHECK_EQ_U64(test, different, DIFFERENT);
}

CTEST_SUITE("scorebook_compare",
            {"thirty_pieces_are_needed", t_thirty_pieces_are_needed},
            {"better_only_when_the_ranges_do_not_touch", t_better_only_when_the_ranges_do_not_touch},
            {"the_same_work_only_younger_is_not_worse", t_the_same_work_only_younger_is_not_worse},
            {"two_equal_models_are_not_different", t_two_equal_models_are_not_different})
