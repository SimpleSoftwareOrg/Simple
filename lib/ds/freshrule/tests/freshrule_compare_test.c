#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/freshrule/freshrule.h"
#include "lib/ds/freshrule/tests/freshrule_kit.h"

typedef struct sums {
    uint32_t compared;
    uint32_t different;
    uint32_t unsteady;
    uint32_t without_fresh;
    uint32_t without_stored;
} sums;

typedef struct gap {
    const char *fresh;
    const char *stored;
    sums wanted;
} gap;

static freshrule_kit g_kit;
static freshrule_result g_result;
static char g_reds[FRESHRULE_KIT_ROWS];
static char g_greens[FRESHRULE_KIT_ROWS];

static freshrule_verdict judge(freshrule_past past) {
    freshrule_judge(&past, &g_kit.night, &g_result);
    return g_result.verdict;
}

static void check_sums(ctest_t *test, const sums *wanted) {
    CHECK_EQ_U64(test, g_result.compared, wanted->compared);
    CHECK_EQ_U64(test, g_result.different, wanted->different);
    CHECK_EQ_U64(test, g_result.unsteady, wanted->unsteady);
    CHECK_EQ_U64(test, g_result.without_fresh, wanted->without_fresh);
    CHECK_EQ_U64(test, g_result.without_stored, wanted->without_stored);
}

static void check_next(ctest_t *test, uint64_t trusted, uint32_t nights) {
    freshrule_past wanted = freshrule_kit_past(trusted, nights);
    CHECK(test, freshrule_kit_same_past(&g_result.next, &wanted));
}

static void check_doubt(ctest_t *test, uint64_t from) {
    freshrule_doubt wanted = {from, freshrule_kit_digest(5), freshrule_kit_digest(7)};
    CHECK(test, freshrule_kit_same_doubt(&g_result.doubt, &wanted));
}

static void check_first(ctest_t *test, uint64_t target, freshrule_said stored, freshrule_said fresh) {
    const freshrule_difference *found = &g_result.differences[0];
    CHECK_EQ_U64(test, found->target, target);
    CHECK_EQ_U64(test, found->stored, stored);
    CHECK_EQ_U64(test, found->fresh, fresh);
    CHECK(test, !found->unsteady);
}

static void t_two_equal_builds_are_the_same(ctest_t *test) {
    const freshrule_past nothing = {0};
    freshrule_kit_night(&g_kit, "ggr", "ggr");
    g_kit.night.fresh_verdict = BUILDASK_RED;
    CHECK_EQ_U64(test, judge(nothing), FRESHRULE_SAME);
    check_sums(test, &(sums){.compared = 3});
    check_next(test, 40, 0);
    CHECK(test, !g_result.loud);
    CHECK(test, freshrule_kit_no_doubt(&g_result));
}

static void t_green_stored_and_red_fresh(ctest_t *test) {
    freshrule_kit_night(&g_kit, "grg", "ggg");
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_ASK_AGAIN);
    check_sums(test, &(sums){.compared = 3, .different = 1});
    check_first(test, 20, FRESHRULE_GREEN, FRESHRULE_RED);
    check_next(test, 30, 0);
    CHECK(test, freshrule_kit_no_doubt(&g_result));
    freshrule_kit_run(&g_kit, "nr");
    freshrule_kit_run(&g_kit, "nr");
    freshrule_kit_run(&g_kit, "");
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    check_doubt(test, 31);
    check_next(test, 30, 0);
}

static void t_red_stored_and_green_fresh(ctest_t *test) {
    freshrule_kit_night(&g_kit, "ggg", "ggr");
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_ASK_AGAIN);
    check_sums(test, &(sums){.compared = 3, .different = 1});
    check_first(test, 30, FRESHRULE_RED, FRESHRULE_GREEN);
    for (uint32_t run = 0; run < 3; run++) freshrule_kit_run(&g_kit, "nng");
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    check_doubt(test, 31);
}

static void check_nothing_compared(ctest_t *test) {
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_NOT_DONE);
    check_sums(test, &(sums){0});
    check_next(test, 30, 1);
    freshrule_kit_night(&g_kit, "gg", "gg");
}

static void t_no_fresh_build_is_not_the_same(ctest_t *test) {
    static const buildask_verdict without[] = {BUILDASK_NOT_PROVEN, BUILDASK_MACHINE_FAULT, (buildask_verdict)0};
    freshrule_kit_night(&g_kit, "gg", "gg");
    for (size_t index = 0; index < sizeof without / sizeof without[0]; index++) {
        g_kit.night.fresh_verdict = without[index];
        check_nothing_compared(test);
    }
    g_kit.night.fresh.tree = freshrule_kit_digest(2);
    check_nothing_compared(test);
    g_kit.night.fresh.engine = freshrule_kit_digest(6);
    check_nothing_compared(test);
    g_kit.night.fresh.image = freshrule_kit_digest(8);
    check_nothing_compared(test);
}

static void t_a_red_without_an_answer_is_no_difference(ctest_t *test) {
    freshrule_kit_night(&g_kit, "r", "g");
    for (uint32_t run = 0; run < 3; run++) freshrule_kit_run(&g_kit, "r");
    g_kit.night.fresh_verdict = BUILDASK_MACHINE_FAULT;
    check_nothing_compared(test);
}

static void t_two_empty_lists_are_not_the_same(ctest_t *test) {
    freshrule_kit_night(&g_kit, "", "");
    check_nothing_compared(test);
}

static void check_gap(ctest_t *test, const sums *wanted) {
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_NOT_DONE);
    check_sums(test, wanted);
}

static void t_a_target_without_a_result_is_not_the_same(ctest_t *test) {
    static const gap gaps[] = {
        {"gn", "gg", {1, 0, 0, 1, 0}},
        {"gg", "gn", {1, 0, 0, 0, 1}},
        {"g", "gg", {1, 0, 0, 1, 0}},
        {"gg", "g", {1, 0, 0, 0, 1}},
        {"gn", "gn", {1, 0, 0, 1, 1}},
    };
    for (size_t index = 0; index < sizeof gaps / sizeof gaps[0]; index++) {
        freshrule_kit_night(&g_kit, gaps[index].fresh, gaps[index].stored);
        check_gap(test, &gaps[index].wanted);
    }
    freshrule_kit_night(&g_kit, "g", "g");
    g_kit.fresh[0].said = (freshrule_said)3;
    check_gap(test, &(sums){.without_fresh = 1});
}

static void t_targets_that_differ_are_gaps_on_both_sides(ctest_t *test) {
    freshrule_kit_night(&g_kit, "g", "g");
    g_kit.fresh[0].target = 5;
    g_kit.stored[0].target = 6;
    check_gap(test, &(sums){.without_fresh = 1, .without_stored = 1});
    freshrule_kit_night(&g_kit, "gg", "gg");
    g_kit.fresh[0].target = 5;
    g_kit.stored[0].target = 6;
    check_gap(test, &(sums){.compared = 1, .without_fresh = 1, .without_stored = 1});
}

static void t_a_difference_counts_more_than_a_gap(ctest_t *test) {
    freshrule_kit_night(&g_kit, "rn", "gg");
    for (uint32_t run = 0; run < 3; run++) freshrule_kit_run(&g_kit, "r");
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    check_sums(test, &(sums){.compared = 1, .different = 1, .without_fresh = 1});
}

static void t_the_largest_number_is_a_target_like_any_other(ctest_t *test) {
    freshrule_kit_night(&g_kit, "gg", "gg");
    g_kit.fresh[1].target = UINT64_MAX;
    g_kit.stored[1].target = UINT64_MAX;
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_SAME);
    check_sums(test, &(sums){.compared = 2});
    freshrule_kit_night(&g_kit, "", "g");
    g_kit.stored[0].target = UINT64_MAX;
    check_gap(test, &(sums){.without_fresh = 1});
}

static void t_rows_behind_the_count_are_not_read(ctest_t *test) {
    freshrule_kit_night(&g_kit, "gg", "gg");
    g_kit.night.fresh.list.count = 1;
    check_gap(test, &(sums){.compared = 1, .without_fresh = 1});
    freshrule_kit_night(&g_kit, "gg", "gg");
    g_kit.night.stored.list.count = 1;
    check_gap(test, &(sums){.compared = 1, .without_stored = 1});
}

static void many(uint32_t count) {
    memset(g_reds, 0, sizeof g_reds);
    memset(g_greens, 0, sizeof g_greens);
    memset(g_reds, 'r', count);
    memset(g_greens, 'g', count);
    freshrule_kit_night(&g_kit, g_reds, g_greens);
}

static void t_more_differences_than_the_list_holds(ctest_t *test) {
    many(256);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_ASK_AGAIN);
    CHECK_EQ_U64(test, g_result.different, 256);
    freshrule_kit_run(&g_kit, g_greens);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_UNSTEADY);
    many(257);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    freshrule_kit_run(&g_kit, g_greens);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    CHECK_EQ_U64(test, g_result.different, 257);
    CHECK_EQ_U64(test, g_result.unsteady, 256);
    CHECK_EQ_U64(test, g_result.differences[255].target, 2560);
    check_doubt(test, 31);
}

CTEST_SUITE("freshrule_compare",
            {"two_equal_builds_are_the_same", t_two_equal_builds_are_the_same},
            {"green_stored_and_red_fresh", t_green_stored_and_red_fresh},
            {"red_stored_and_green_fresh", t_red_stored_and_green_fresh},
            {"no_fresh_build_is_not_the_same", t_no_fresh_build_is_not_the_same},
            {"a_red_without_an_answer_is_no_difference", t_a_red_without_an_answer_is_no_difference},
            {"two_empty_lists_are_not_the_same", t_two_empty_lists_are_not_the_same},
            {"a_target_without_a_result_is_not_the_same", t_a_target_without_a_result_is_not_the_same},
            {"targets_that_differ_are_gaps_on_both_sides", t_targets_that_differ_are_gaps_on_both_sides},
            {"a_difference_counts_more_than_a_gap", t_a_difference_counts_more_than_a_gap},
            {"the_largest_number_is_a_target_like_any_other", t_the_largest_number_is_a_target_like_any_other},
            {"rows_behind_the_count_are_not_read", t_rows_behind_the_count_are_not_read},
            {"more_differences_than_the_list_holds", t_more_differences_than_the_list_holds})
