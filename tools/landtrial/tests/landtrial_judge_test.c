#include "ctest/ctest.h"
#include "tools/landtrial/landtrial.h"

static landtrial_sum g_simple;
static landtrial_sum g_order;
static landtrial_sum g_rules[LANDTRIAL_SIMPLE_RULES];

static void set_good(landtrial_sum *sum) {
    *sum = (landtrial_sum){.all = {[LANDTRIAL_CHANGES] = 200, [LANDTRIAL_LANDED] = 100, [LANDTRIAL_90TH_S] = 600, [LANDTRIAL_BUILD_WORK_S] = 400}};
}

static uint32_t failures_with(landtrial_measure measure, uint64_t value) {
    set_good(&g_simple);
    set_good(&g_order);
    g_order.all[measure] = value;
    return landtrial_failures(&g_order, &g_simple);
}

static void t_a_single_wrong_landing_fails(ctest_t *test) {
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_WRONGLY_LANDED, 0), 0);
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_WRONGLY_LANDED, 1), LANDTRIAL_FAILS_LANDED);
}

static void t_wrong_blame_may_be_one_in_200_changes(ctest_t *test) {
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_WRONG_BLAME, 1), 0);
    g_order.all[LANDTRIAL_CHANGES] = 199;
    CHECK_EQ_U64(test, landtrial_failures(&g_order, &g_simple), LANDTRIAL_FAILS_BLAME);
}

static void t_the_90th_wait_may_be_equal_but_not_longer(ctest_t *test) {
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_90TH_S, 600), 0);
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_90TH_S, 601), LANDTRIAL_FAILS_WAIT);
}

static void t_build_work_for_each_landing_may_be_a_quarter_more(ctest_t *test) {
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_BUILD_WORK_S, 500), 0);
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_BUILD_WORK_S, 501), LANDTRIAL_FAILS_WORK);
    g_order.all[LANDTRIAL_LANDED] = 50;
    g_order.all[LANDTRIAL_BUILD_WORK_S] = 250;
    CHECK_EQ_U64(test, landtrial_failures(&g_order, &g_simple), 0);
    g_order.all[LANDTRIAL_BUILD_WORK_S] = 251;
    CHECK_EQ_U64(test, landtrial_failures(&g_order, &g_simple), LANDTRIAL_FAILS_WORK);
}

static void t_what_is_left_over_or_never_lands_fails(ctest_t *test) {
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_LEFT_OVER, 1), LANDTRIAL_FAILS_END);
    CHECK_EQ_U64(test, failures_with(LANDTRIAL_WORLDS_WITHOUT_LANDING, 1), LANDTRIAL_FAILS_WAIT | LANDTRIAL_FAILS_END);
}

static void t_no_landing_in_both_is_not_good(ctest_t *test) {
    set_good(&g_order);
    g_order.all[LANDTRIAL_LANDED] = 0;
    g_order.all[LANDTRIAL_WORLDS_WITHOUT_LANDING] = 1;
    CHECK_EQ_U64(test, landtrial_failures(&g_order, &g_order), LANDTRIAL_FAILS_END);
}

static void set_rules(const uint64_t *blames, const uint64_t *waits) {
    for (uint32_t index = 0; index < LANDTRIAL_SIMPLE_RULES; index++) {
        set_good(&g_rules[index]);
        g_rules[index].all[LANDTRIAL_WRONG_BLAME] = blames[index];
        g_rules[index].all[LANDTRIAL_90TH_S] = waits[index];
    }
}

static void t_least_wrong_blame_wins_then_the_shorter_wait(ctest_t *test) {
    set_rules((const uint64_t[]){3, 2, 1, 2}, (const uint64_t[]){10, 20, 900, 30});
    CHECK_EQ_U64(test, landtrial_best_simple(g_rules), 2);
    set_rules((const uint64_t[]){3, 1, 1, 1}, (const uint64_t[]){10, 900, 800, 850});
    CHECK_EQ_U64(test, landtrial_best_simple(g_rules), 2);
    set_rules((const uint64_t[]){1, 1, 1, 1}, (const uint64_t[]){800, 800, 900, 800});
    CHECK_EQ_U64(test, landtrial_best_simple(g_rules), 0);
}

static void t_a_rule_that_lands_nothing_has_the_longest_wait(ctest_t *test) {
    set_rules((const uint64_t[]){1, 1, 1, 1}, (const uint64_t[]){0, 800, 900, 1000});
    g_rules[0].all[LANDTRIAL_WORLDS_WITHOUT_LANDING] = 1;
    CHECK_EQ_U64(test, landtrial_best_simple(g_rules), 1);
}

CTEST_SUITE("landtrial_judge",
            {"a_single_wrong_landing_fails", t_a_single_wrong_landing_fails},
            {"wrong_blame_may_be_one_in_200_changes", t_wrong_blame_may_be_one_in_200_changes},
            {"the_90th_wait_may_be_equal_but_not_longer", t_the_90th_wait_may_be_equal_but_not_longer},
            {"build_work_for_each_landing_may_be_a_quarter_more", t_build_work_for_each_landing_may_be_a_quarter_more},
            {"what_is_left_over_or_never_lands_fails", t_what_is_left_over_or_never_lands_fails},
            {"no_landing_in_both_is_not_good", t_no_landing_in_both_is_not_good},
            {"least_wrong_blame_wins_then_the_shorter_wait", t_least_wrong_blame_wins_then_the_shorter_wait},
            {"a_rule_that_lands_nothing_has_the_longest_wait", t_a_rule_that_lands_nothing_has_the_longest_wait})
