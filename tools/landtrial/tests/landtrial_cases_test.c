#include <string.h>

#include "ctest/ctest.h"
#include "tools/landtrial/tests/landtrial_kit.h"

enum { MACHINE_SLOTS = 8, HOUR_S = 3600, RUNS = 3, SICK_CHECKS = 10, FEW = 100, MANY_LEAST = 240, MANY_MOST = 280 };
enum { OFTEN_REDS = 7, OFTEN_RUNS = 11, SELDOM_REDS = 3, SELDOM_RUNS = 19 };

static landworld_answer g_answer;

static bool is_named(uint32_t index, const char *words) {
    return strstr(landtrial_cases[index].name, words) != NULL;
}

static const landtrial_case *named(const char *words) {
    for (uint32_t index = 0; index < LANDTRIAL_CASES; index++) {
        if (is_named(index, words)) return &landtrial_cases[index];
    }
    return NULL;
}

static landworld *start(ctest_t *test, uint32_t index, uint64_t seed) {
    landtrial_room *room = &landtrial_kit_room;
    landtrial_world(&room->config, &landtrial_cases[index], seed);
    CHECK(test, landworld_invent(&room->plan, &room->config) && landworld_start(&room->world, &room->plan));
    return &room->world;
}

static void t_only_the_guilty_case_has_26_percent_guilty_changes(ctest_t *test) {
    for (uint32_t index = 0; index < LANDTRIAL_CASES; index++) {
        uint32_t permille = 0;
        for (uint64_t seed = 1; seed <= LANDTRIAL_SEEDS; seed++) permille += landworld_guilty_permille(start(test, index, seed));
        permille /= LANDTRIAL_SEEDS;
        if (is_named(index, "26% guilty")) CHECK(test, permille >= MANY_LEAST && permille <= MANY_MOST);
        else CHECK(test, permille > 0 && permille < FEW);
    }
}

static void t_only_the_broken_main_is_broken_from_outside_for_an_hour(ctest_t *test) {
    for (uint32_t index = 0; index < LANDTRIAL_CASES; index++) {
        const landworld_plan *plan = start(test, index, 1)->plan;
        const landworld_change *added = &plan->changes[plan->config.changes];
        CHECK_EQ_U64(test, plan->added, is_named(index, "main broken for an hour") ? 2 : 0);
        if (plan->added == 0) continue;
        CHECK(test, added[0].outside && added[0].effect == LANDWORLD_BREAKS_UNTIL);
        CHECK(test, added[1].repair);
        CHECK_EQ_U64(test, added[1].arrives_s - added[0].arrives_s, HOUR_S);
    }
}

static bool is_always_red(ctest_t *test, landworld *world, uint32_t machine, uint32_t check) {
    const landworld_order order = {.machine = machine, .slots = MACHINE_SLOTS};
    uint32_t reds = 0;
    for (uint32_t run = 0; run < RUNS; run++) {
        CHECK_EQ_U64(test, landworld_run(world, &order, check, &g_answer), LANDWORLD_OK);
        reds += g_answer.reds;
    }
    return reds == RUNS;
}

static void t_only_the_sick_machine_is_always_red_for_some_checks(ctest_t *test) {
    for (uint32_t index = 0; index < LANDTRIAL_CASES; index++) {
        landworld *world = start(test, index, 1);
        uint32_t sick = 0;
        for (uint32_t check = 0; check < world->plan->config.checks; check++) {
            if (is_always_red(test, world, 0, check) && !is_always_red(test, world, 1, check)) sick++;
        }
        if (is_named(index, "a machine always red")) CHECK(test, sick >= SICK_CHECKS);
        else CHECK(test, sick < SICK_CHECKS / 2);
    }
}

static void t_only_the_last_case_is_red_in_7_of_11_and_only_shown(ctest_t *test) {
    for (uint32_t index = 0; index < LANDTRIAL_CASES; index++) {
        const bool is_often = is_named(index, "7 of 11");
        const landworld_faults *faults = &start(test, index, 1)->plan->config.faults;
        CHECK_EQ_U64(test, faults->unsteady_reds, is_often ? OFTEN_REDS : SELDOM_REDS);
        CHECK_EQ_U64(test, faults->unsteady_runs, is_often ? OFTEN_RUNS : SELDOM_RUNS);
        CHECK(test, landtrial_cases[index].is_only_shown == is_often);
        CHECK(test, is_often == (index == LANDTRIAL_CASES - 1u));
    }
}

static void t_quick_slow_few_and_many_are_what_they_say(ctest_t *test) {
    const landtrial_case *few = named("few changes");
    const landtrial_case *many = named("many changes");
    CHECK(test, few != NULL && many != NULL);
    CHECK(test, few->changes_an_hour < many->changes_an_hour);
    for (uint32_t index = 0; index < LANDTRIAL_CASES; index++) {
        const bool is_slow = is_named(index, "slow builds");
        CHECK(test, (landtrial_cases[index].build_fixed_s > few->build_fixed_s) == is_slow);
        CHECK(test, (landtrial_cases[index].check_most_s > few->check_most_s) == is_slow);
    }
}

CTEST_SUITE("landtrial_cases",
            {"only_the_guilty_case_has_26_percent_guilty_changes", t_only_the_guilty_case_has_26_percent_guilty_changes},
            {"only_the_broken_main_is_broken_from_outside_for_an_hour", t_only_the_broken_main_is_broken_from_outside_for_an_hour},
            {"only_the_sick_machine_is_always_red_for_some_checks", t_only_the_sick_machine_is_always_red_for_some_checks},
            {"only_the_last_case_is_red_in_7_of_11_and_only_shown", t_only_the_last_case_is_red_in_7_of_11_and_only_shown},
            {"quick_slow_few_and_many_are_what_they_say", t_quick_slow_few_and_many_are_what_they_say})
