#include "ctest/ctest.h"
#include "tools/landtrial/tests/landtrial_kit.h"

enum { ONE_BY_ONE = 0, ONE_ELSEWHERE, BATCHES, BATCHES_ELSEWHERE, VOID_S = 3600, SLOTS = 8 };

static landtrial_sum g_sums[2][LANDTRIAL_RULES];
static landworld_answer g_answer;

static landtrial_case sick(void) {
    landtrial_case tried = landtrial_kit_calm();
    tried.changes_an_hour = 60;
    tried.changes = 30;
    tried.sick_one_in = 5;
    tried.breaks_permille = 200;
    tried.unsteady_reds = 3;
    tried.unsteady_runs = 19;
    return tried;
}

static void run_seed(ctest_t *test, const landtrial_case *tried, uint32_t index) {
    landtrial_request request = landtrial_kit_request(tried, 1);
    request.seeds = 1;
    request.first_seed = 1u + index;
    CHECK(test, landtrial_run_case(&landtrial_kit_room, &request, tried));
    for (uint32_t rule = 0; rule < LANDTRIAL_RULES; rule++) g_sums[index][rule] = landtrial_kit_room.rules[rule];
}

static uint64_t larger(uint64_t one, uint64_t other) {
    return one > other ? one : other;
}

static void t_two_seeds_are_summed_and_the_worst_is_kept(ctest_t *test) {
    const landtrial_case tried = sick();
    const landtrial_request request = landtrial_kit_request(&tried, 1);
    run_seed(test, &tried, 0);
    run_seed(test, &tried, 1);
    CHECK(test, landtrial_run_case(&landtrial_kit_room, &request, &tried));
    CHECK(test, g_sums[0][ONE_BY_ONE].all[LANDTRIAL_WRONG_BLAME] != g_sums[1][ONE_BY_ONE].all[LANDTRIAL_WRONG_BLAME]);
    for (uint32_t rule = 0; rule < LANDTRIAL_RULES; rule++) {
        const uint64_t *both = landtrial_kit_room.rules[rule].all;
        const uint64_t *one = g_sums[0][rule].all;
        const uint64_t *other = g_sums[1][rule].all;
        for (uint32_t measure = 0; measure < LANDTRIAL_MEASURES; measure++) {
            const bool is_worst = measure == LANDTRIAL_WRONG_BLAME_WORST || measure == LANDTRIAL_WRONGLY_LANDED_WORST;
            CHECK_EQ_U64(test, both[measure], is_worst ? larger(one[measure], other[measure]) : one[measure] + other[measure]);
        }
        CHECK_EQ_U64(test, one[LANDTRIAL_WRONG_BLAME_WORST], one[LANDTRIAL_WRONG_BLAME]);
    }
}

static void t_the_four_simple_rules_are_in_their_places(ctest_t *test) {
    const landtrial_case tried = sick();
    const landtrial_request request = landtrial_kit_request(&tried, 1);
    const landtrial_sum *rules = landtrial_kit_room.rules;
    CHECK(test, landtrial_run_case(&landtrial_kit_room, &request, &tried));
    CHECK(test, rules[ONE_BY_ONE].all[LANDTRIAL_WRONG_BLAME] > rules[ONE_ELSEWHERE].all[LANDTRIAL_WRONG_BLAME]);
    CHECK(test, rules[BATCHES].all[LANDTRIAL_WRONG_BLAME] > rules[BATCHES_ELSEWHERE].all[LANDTRIAL_WRONG_BLAME]);
    CHECK(test, rules[ONE_ELSEWHERE].all[LANDTRIAL_BUILDS] >= rules[ONE_ELSEWHERE].all[LANDTRIAL_LANDED]);
    CHECK(test, rules[BATCHES_ELSEWHERE].all[LANDTRIAL_BUILDS] < rules[ONE_ELSEWHERE].all[LANDTRIAL_BUILDS]);
}

static void t_a_red_main_is_measured(ctest_t *test) {
    landtrial_case tried = landtrial_kit_calm();
    const landtrial_request request = landtrial_kit_request(&tried, 1);
    tried.changes_an_hour = 3;
    CHECK(test, landtrial_run_case(&landtrial_kit_room, &request, &tried));
    CHECK_EQ_U64(test, landtrial_kit_room.rules[LANDTRIAL_ORDER].all[LANDTRIAL_UNTOUCHED_S], 0);
    tried.main_breaks = 1;
    CHECK(test, landtrial_run_case(&landtrial_kit_room, &request, &tried));
    CHECK(test, landtrial_kit_room.rules[LANDTRIAL_ORDER].all[LANDTRIAL_UNTOUCHED_S] > 0);
}

static void t_a_first_build_ends_on_one_machine_before_it_is_void(ctest_t *test) {
    const landworld_order order = {.machine = 1, .slots = SLOTS};
    for (uint32_t index = 0; index < LANDTRIAL_CASES * LANDTRIAL_SEEDS; index++) {
        landtrial_world(&landtrial_kit_room.config, &landtrial_cases[index % LANDTRIAL_CASES], 1u + index / LANDTRIAL_CASES);
        CHECK(test, landworld_invent(&landtrial_kit_room.plan, &landtrial_kit_room.config));
        CHECK(test, landworld_start(&landtrial_kit_room.world, &landtrial_kit_room.plan));
        CHECK_EQ_U64(test, landworld_build(&landtrial_kit_room.world, &order, &g_answer), LANDWORLD_OK);
        CHECK(test, g_answer.time_s < VOID_S);
    }
}

CTEST_SUITE("landtrial_run",
            {"two_seeds_are_summed_and_the_worst_is_kept", t_two_seeds_are_summed_and_the_worst_is_kept},
            {"the_four_simple_rules_are_in_their_places", t_the_four_simple_rules_are_in_their_places},
            {"a_red_main_is_measured", t_a_red_main_is_measured},
            {"a_first_build_ends_on_one_machine_before_it_is_void", t_a_first_build_ends_on_one_machine_before_it_is_void})
