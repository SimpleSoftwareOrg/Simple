#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/scorebook/scorebook.h"

typedef struct scorebook_known {
    uint32_t hits;
    uint32_t of;
    scorebook_range range;
} scorebook_known;

static void check_known(ctest_t *test, const scorebook_known *known) {
    scorebook_range range = scorebook_range_of(known->hits, known->of);
    CHECK_EQ_U64(test, range.low_ppm, known->range.low_ppm);
    CHECK_EQ_U64(test, range.high_ppm, known->range.high_ppm);
}

static void t_ranges(ctest_t *test) {
    static const scorebook_known known[] = {
        {0, 30, {0, 113518}},
        {15, 30, {331540, 668460}},
        {21, 30, {521240, 833354}},
        {29, 30, {833295, 994089}},
        {30, 30, {886482, 1000000}},
        {1, 64, {2763, 83343}},
        {32, 64, {381019, 618981}},
        {58, 64, {810169, 956322}},
        {450, 900, {467402, 532598}},
        {64000, 128000, {497260, 502740}},
    };
    for (uint32_t index = 0; index < sizeof known / sizeof known[0]; index++) check_known(test, &known[index]);
}

static void t_without_a_sense_everything_is_possible(ctest_t *test) {
    static const scorebook_known known[] = {
        {0, 0, {0, 1000000}},
        {2, 1, {0, 1000000}},
        {1, SCOREBOOK_OF_MOST + 1, {0, 1000000}},
        {UINT32_MAX, UINT32_MAX, {0, 1000000}},
    };
    for (uint32_t index = 0; index < sizeof known / sizeof known[0]; index++) check_known(test, &known[index]);
}

CTEST_SUITE("scorebook_range",
            {"ranges", t_ranges},
            {"without_a_sense_everything_is_possible", t_without_a_sense_everything_is_possible})
