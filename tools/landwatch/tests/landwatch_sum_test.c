#include "ctest/ctest.h"
#include "tools/landwatch/tests/landwatch_kit.h"

enum { ODD_ONE = 101, WORDS = 5 };

typedef struct landwatch_wanted {
    uint32_t pairs[2][2];
    uint32_t unexplained;
    uint32_t wrong_greens;
    bool reached;
} landwatch_wanted;

typedef struct landwatch_span {
    uint32_t middle_s;
    uint32_t longest_s;
} landwatch_span;

static const char *const g_words[WORDS] = {"unsteady", "their machine", "our machine", "check is not asked here", "our fault"};
static landwatch g_watch;

static landwatch_sum sum_of(ctest_t *test) {
    CHECK(test, landwatch_kit_build(&g_watch));
    return landwatch_add_up(&g_watch);
}

static void equal_trees(uint32_t count) {
    landwatch_kit_begin();
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, count);
    landwatch_kit_greens(LANDWATCH_KIT_THEIRS, 1, count);
}

static void sum_is(ctest_t *test, const landwatch_sum *sum, const landwatch_wanted *wanted) {
    CHECK_EQ_MEM(test, sum->pairs, sizeof sum->pairs, wanted->pairs, sizeof wanted->pairs);
    CHECK_EQ_U64(test, sum->unexplained, wanted->unexplained);
    CHECK_EQ_U64(test, sum->wrong_greens, wanted->wrong_greens);
    CHECK_EQ_U64(test, sum->reached, wanted->reached);
}

static landwatch_sum with_one_difference(ctest_t *test, bool green_here, const char *word) {
    static const landwatch_kit_told green = {ODD_ONE, "green", 60, "-"};
    static const landwatch_kit_told red = {ODD_ONE, "red", 60, "lint"};
    equal_trees(100);
    landwatch_kit_line(LANDWATCH_KIT_OURS, green_here ? &green : &red);
    landwatch_kit_line(LANDWATCH_KIT_THEIRS, green_here ? &red : &green);
    if (word != NULL) landwatch_kit_reason(ODD_ONE, word, "It was looked at.");
    return sum_of(test);
}

static void t_ninety_nine_are_not_reached(ctest_t *test) {
    landwatch_sum sum;
    equal_trees(99);
    sum = sum_of(test);
    CHECK_EQ_U64(test, sum.compared, 99);
    sum_is(test, &sum, &(landwatch_wanted){{{99, 0}, {0, 0}}, 0, 0, false});
    equal_trees(100);
    sum = sum_of(test);
    CHECK_EQ_U64(test, sum.compared, 100);
    sum_is(test, &sum, &(landwatch_wanted){{{100, 0}, {0, 0}}, 0, 0, true});
}

static void t_green_here_and_red_there_is_never_reached(ctest_t *test) {
    landwatch_sum sum = with_one_difference(test, true, NULL);
    sum_is(test, &sum, &(landwatch_wanted){{{100, 1}, {0, 0}}, 1, 0, false});
    for (uint32_t index = 0; index + 1u < WORDS; index++) {
        sum = with_one_difference(test, true, g_words[index]);
        sum_is(test, &sum, &(landwatch_wanted){{{100, 1}, {0, 0}}, 0, 0, true});
    }
    sum = with_one_difference(test, true, "our fault");
    sum_is(test, &sum, &(landwatch_wanted){{{100, 1}, {0, 0}}, 0, 1, false});
}

static void t_red_here_and_green_there_needs_a_sentence(ctest_t *test) {
    landwatch_sum sum = with_one_difference(test, false, NULL);
    sum_is(test, &sum, &(landwatch_wanted){{{100, 0}, {1, 0}}, 1, 0, false});
    for (uint32_t index = 0; index < WORDS; index++) {
        sum = with_one_difference(test, false, g_words[index]);
        sum_is(test, &sum, &(landwatch_wanted){{{100, 0}, {1, 0}}, 0, 0, true});
    }
}

static void lines_of(landwatch_kit_file file, const landwatch_kit_told *told, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) landwatch_kit_line(file, &told[index]);
}

static void t_one_side_alone_is_not_equal(ctest_t *test) {
    static const landwatch_kit_told here[] = {{211, "green", 60, "-"}, {212, "green", 60, "-"}, {213, "red", 60, "lint"},
                                              {221, "none", 0, "-"},   {231, "none", 0, "-"},   {232, "none", 0, "-"}};
    static const landwatch_kit_told there[] = {{211, "none", 0, "-"},   {212, "none", 0, "-"},   {213, "none", 0, "-"},
                                               {221, "green", 60, "-"}, {222, "green", 60, "-"}, {231, "none", 0, "-"}};
    landwatch_sum sum;
    equal_trees(99);
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 201, 205);
    lines_of(LANDWATCH_KIT_OURS, here, sizeof here / sizeof here[0]);
    lines_of(LANDWATCH_KIT_THEIRS, there, sizeof there / sizeof there[0]);
    sum = sum_of(test);
    CHECK_EQ_U64(test, sum.compared, 99);
    CHECK_EQ_U64(test, sum.only[LANDWATCH_HERE], 8);
    CHECK_EQ_U64(test, sum.only[LANDWATCH_THERE], 2);
    CHECK_EQ_U64(test, sum.neither, 2);
    sum_is(test, &sum, &(landwatch_wanted){{{99, 0}, {0, 0}}, 0, 0, false});
}

static void t_two_reds_are_equal_whatever_was_red_first(ctest_t *test) {
    landwatch_sum sum;
    landwatch_kit_begin();
    landwatch_kit_line(LANDWATCH_KIT_OURS, &(landwatch_kit_told){1, "red", 60, "one"});
    landwatch_kit_line(LANDWATCH_KIT_THEIRS, &(landwatch_kit_told){1, "red", 60, "two"});
    sum = sum_of(test);
    sum_is(test, &sum, &(landwatch_wanted){{{0, 0}, {0, 1}}, 0, 0, false});
}

static void times_are(ctest_t *test, landwatch_span here, landwatch_span there) {
    landwatch_sum sum = sum_of(test);
    CHECK_EQ_U64(test, sum.middle_s[LANDWATCH_HERE], here.middle_s);
    CHECK_EQ_U64(test, sum.longest_s[LANDWATCH_HERE], here.longest_s);
    CHECK_EQ_U64(test, sum.middle_s[LANDWATCH_THERE], there.middle_s);
    CHECK_EQ_U64(test, sum.longest_s[LANDWATCH_THERE], there.longest_s);
}

static void t_times_are_those_of_compared_trees(ctest_t *test) {
    static const landwatch_kit_told here[] = {{1, "green", 5, "-"}, {2, "green", 1, "-"}, {3, "red", 9, "lint"},
                                              {4, "green", 3, "-"}, {5, "green", 5000, "-"}};
    static const landwatch_kit_told there[] = {{4, "green", 10, "-"}, {3, "red", 40, "lint"}, {2, "green", 20, "-"},
                                               {1, "green", 30, "-"}, {5, "none", 7000, "-"}};
    static const landwatch_kit_told far_there[] = {{1, "green", UINT32_MAX, "-"}, {2, "green", 0, "-"}, {3, "red", 8, "lint"}};
    landwatch_kit_begin();
    lines_of(LANDWATCH_KIT_OURS, here, 5);
    lines_of(LANDWATCH_KIT_THEIRS, there, 5);
    times_are(test, (landwatch_span){3, 9}, (landwatch_span){20, 40});
    landwatch_kit_begin();
    lines_of(LANDWATCH_KIT_OURS, here, 3);
    lines_of(LANDWATCH_KIT_THEIRS, far_there, 3);
    times_are(test, (landwatch_span){5, 9}, (landwatch_span){8, UINT32_MAX});
}

static void t_an_explanation_without_a_difference_is_idle(ctest_t *test) {
    landwatch_sum sum;
    landwatch_kit_begin();
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, 2);
    landwatch_kit_greens(LANDWATCH_KIT_THEIRS, 1, 1);
    landwatch_kit_reason(1, "unsteady", "Not needed.");
    landwatch_kit_reason(2, "unsteady", "Not needed.");
    landwatch_kit_reason(9, "our fault", "Not needed.");
    sum = sum_of(test);
    CHECK_EQ_U64(test, sum.idle, 3);
    CHECK_EQ_U64(test, sum.wrong_greens, 0);
}

CTEST_SUITE("landwatch_sum",
            {"ninety_nine_are_not_reached", t_ninety_nine_are_not_reached},
            {"green_here_and_red_there_is_never_reached", t_green_here_and_red_there_is_never_reached},
            {"red_here_and_green_there_needs_a_sentence", t_red_here_and_green_there_needs_a_sentence},
            {"one_side_alone_is_not_equal", t_one_side_alone_is_not_equal},
            {"two_reds_are_equal_whatever_was_red_first", t_two_reds_are_equal_whatever_was_red_first},
            {"times_are_those_of_compared_trees", t_times_are_those_of_compared_trees},
            {"an_explanation_without_a_difference_is_idle", t_an_explanation_without_a_difference_is_idle})
