#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/against/tests/against_kit.h"

typedef struct judge_case {
    uint64_t ours;
    uint64_t theirs;
    uint64_t ppm;
    usage_against_word word;
} judge_case;

static usage_against_group judge_group;

static void check_pair(ctest_t *test, const judge_case *want) {
    uint64_t ppm = 99;
    memset(&judge_group, 0, sizeof judge_group);
    judge_group.ours.tokens[USAGE_AGAINST_FRESH] = want->ours;
    judge_group.ours.known = 1u << USAGE_AGAINST_FRESH;
    judge_group.theirs.tokens[USAGE_AGAINST_FRESH] = want->theirs;
    judge_group.theirs.known = 1u << USAGE_AGAINST_FRESH;
    CHECK(test, usage_against_ppm(want->ours, want->theirs, &ppm));
    CHECK_EQ_U64(test, ppm, want->ppm);
    CHECK_EQ_U64(test, usage_against_judge(&judge_group, USAGE_AGAINST_FRESH), want->word);
}

static void t_five_percent(ctest_t *test) {
    check_pair(test, &(judge_case){1049, 1000, 49000, USAGE_AGAINST_FITS});
    check_pair(test, &(judge_case){1050, 1000, 50000, USAGE_AGAINST_FITS});
    check_pair(test, &(judge_case){1051, 1000, 51000, USAGE_AGAINST_DIFFERS});
    check_pair(test, &(judge_case){951, 1000, 49000, USAGE_AGAINST_FITS});
    check_pair(test, &(judge_case){950, 1000, 50000, USAGE_AGAINST_FITS});
    check_pair(test, &(judge_case){949, 1000, 51000, USAGE_AGAINST_DIFFERS});
}

static void t_the_largest_numbers(ctest_t *test) {
    static const uint64_t limit = UINT64_C(10000000000000);
    check_pair(test, &(judge_case){limit, UINT64_C(9523809523810), 50000, USAGE_AGAINST_FITS});
    check_pair(test, &(judge_case){limit, UINT64_C(9523809523809), 50001, USAGE_AGAINST_DIFFERS});
    check_pair(test, &(judge_case){limit, 1, UINT64_C(9999999999999000000), USAGE_AGAINST_DIFFERS});
    check_pair(test, &(judge_case){1, limit, 1000000, USAGE_AGAINST_DIFFERS});
}

static void t_zero_is_a_number(ctest_t *test) {
    uint64_t ppm = 99;
    check_pair(test, &(judge_case){0, 0, 0, USAGE_AGAINST_FITS});
    check_pair(test, &(judge_case){0, 1, 1000000, USAGE_AGAINST_DIFFERS});
    memset(&judge_group, 0, sizeof judge_group);
    judge_group.ours.tokens[USAGE_AGAINST_FRESH] = 1;
    judge_group.ours.known = 1u << USAGE_AGAINST_FRESH;
    judge_group.theirs.known = 1u << USAGE_AGAINST_FRESH;
    CHECK(test, !usage_against_ppm(1, 0, &ppm));
    CHECK_EQ_U64(test, ppm, 0);
    CHECK_EQ_U64(test, usage_against_judge(&judge_group, USAGE_AGAINST_FRESH), USAGE_AGAINST_DIFFERS);
}

static void t_not_known_is_no_number(ctest_t *test) {
    memset(&judge_group, 0, sizeof judge_group);
    judge_group.ours.known = 1u << USAGE_AGAINST_FRESH;
    CHECK_EQ_U64(test, usage_against_judge(&judge_group, USAGE_AGAINST_FRESH), USAGE_AGAINST_NO_TOTAL);
    memset(&judge_group, 0, sizeof judge_group);
    judge_group.theirs.known = 1u << USAGE_AGAINST_FRESH;
    CHECK_EQ_U64(test, usage_against_judge(&judge_group, USAGE_AGAINST_FRESH), USAGE_AGAINST_NOT_COUNTED);
    memset(&judge_group, 0, sizeof judge_group);
    CHECK_EQ_U64(test, usage_against_judge(&judge_group, USAGE_AGAINST_FRESH), USAGE_AGAINST_NO_TOTAL);
}

CTEST_SUITE("usage_against_judge", {"five_percent", t_five_percent}, {"the_largest_numbers", t_the_largest_numbers},
            {"zero_is_a_number", t_zero_is_a_number}, {"not_known_is_no_number", t_not_known_is_no_number})
