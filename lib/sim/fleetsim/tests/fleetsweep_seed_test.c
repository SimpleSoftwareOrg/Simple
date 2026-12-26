#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetsweep.h"

enum { SEEDS_IN_A_TEST = 5 };

static void check_five(ctest_t *test, uint32_t group) {
    static fleetsweep_plan plan;
    static fleetsweep_result result;
    static char text[FLEETSWEEP_TEXT_BYTES];
    for (uint32_t index = 1; index <= SEEDS_IN_A_TEST; index++) {
        fleetsweep_plan_make(&plan, (uint64_t)group * SEEDS_IN_A_TEST + index);
        fleetsweep_run(&plan, FLEETSWEEP_NO_PLANT, &result);
        CHECK_EQ_U64(test, result.broken, 0);
        if (result.broken == 0) continue;
        (void)fleetsweep_say(text, &plan, &result);
        printf("%s", text);
    }
}

static void t_seeds_1_to_5(ctest_t *test) {
    check_five(test, 0);
}

static void t_seeds_6_to_10(ctest_t *test) {
    check_five(test, 1);
}

static void t_seeds_11_to_15(ctest_t *test) {
    check_five(test, 2);
}

static void t_seeds_16_to_20(ctest_t *test) {
    check_five(test, 3);
}

static void t_seeds_21_to_25(ctest_t *test) {
    check_five(test, 4);
}

static void t_seeds_26_to_30(ctest_t *test) {
    check_five(test, 5);
}

static void t_seeds_31_to_35(ctest_t *test) {
    check_five(test, 6);
}

static void t_seeds_36_to_40(ctest_t *test) {
    check_five(test, 7);
}

static void t_seeds_41_to_45(ctest_t *test) {
    check_five(test, 8);
}

static void t_seeds_46_to_50(ctest_t *test) {
    check_five(test, 9);
}

static void t_seeds_51_to_55(ctest_t *test) {
    check_five(test, 10);
}

static void t_seeds_56_to_60(ctest_t *test) {
    check_five(test, 11);
}

static void t_seeds_61_to_65(ctest_t *test) {
    check_five(test, 12);
}

static void t_seeds_66_to_70(ctest_t *test) {
    check_five(test, 13);
}

static void t_seeds_71_to_75(ctest_t *test) {
    check_five(test, 14);
}

static void t_seeds_76_to_80(ctest_t *test) {
    check_five(test, 15);
}

static void t_seeds_81_to_85(ctest_t *test) {
    check_five(test, 16);
}

static void t_seeds_86_to_90(ctest_t *test) {
    check_five(test, 17);
}

static void t_seeds_91_to_95(ctest_t *test) {
    check_five(test, 18);
}

static void t_seeds_96_to_100(ctest_t *test) {
    check_five(test, 19);
}

CTEST_SUITE("fleetsweep_seed",
    {"seeds_1_to_5", t_seeds_1_to_5},
    {"seeds_6_to_10", t_seeds_6_to_10},
    {"seeds_11_to_15", t_seeds_11_to_15},
    {"seeds_16_to_20", t_seeds_16_to_20},
    {"seeds_21_to_25", t_seeds_21_to_25},
    {"seeds_26_to_30", t_seeds_26_to_30},
    {"seeds_31_to_35", t_seeds_31_to_35},
    {"seeds_36_to_40", t_seeds_36_to_40},
    {"seeds_41_to_45", t_seeds_41_to_45},
    {"seeds_46_to_50", t_seeds_46_to_50},
    {"seeds_51_to_55", t_seeds_51_to_55},
    {"seeds_56_to_60", t_seeds_56_to_60},
    {"seeds_61_to_65", t_seeds_61_to_65},
    {"seeds_66_to_70", t_seeds_66_to_70},
    {"seeds_71_to_75", t_seeds_71_to_75},
    {"seeds_76_to_80", t_seeds_76_to_80},
    {"seeds_81_to_85", t_seeds_81_to_85},
    {"seeds_86_to_90", t_seeds_86_to_90},
    {"seeds_91_to_95", t_seeds_91_to_95},
    {"seeds_96_to_100", t_seeds_96_to_100})
