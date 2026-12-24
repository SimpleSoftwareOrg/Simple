#include "ctest/ctest.h"
#include "tools/landtrial/tests/landtrial_kit.h"

enum { ONE_BY_ONE = 0, ONE_ELSEWHERE, BATCHES, BATCHES_ELSEWHERE, VOID_S = 3600, SLOTS = 8, MAIN_BROKEN = 4, BROKEN_FOR_LONG_S = 9 * VOID_S };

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

static void score_different_numbers(landscore *score) {
    *score = (landscore){.landed = 100, .landed_unsteady = 7, .wrong_landings = 11, .sent_back = 200, .wrongly_sent_back = 13, .taken_back = 400,
                         .left_over = 800, .builds = 17, .runs = 19, .build_work_s = 23, .run_work_s = 29, .wait_median_s = 31, .wait_90th_s = 37,
                         .wait_longest_s = 41, .builds_each_permille = 43, .build_work_each_s = 47, .wait_count = 53};
}

static void t_each_measure_is_its_own_number_of_the_score(ctest_t *test) {
    landtrial_room *room = &landtrial_kit_room;
    landtrial_sum sum = {.all = {0}};
    landtrial_world(&room->config, &landtrial_cases[MAIN_BROKEN], 1);
    CHECK(test, landworld_invent(&room->plan, &room->config) && landworld_start(&room->world, &room->plan));
    CHECK(test, landworld_advance(&room->world, BROKEN_FOR_LONG_S));
    score_different_numbers(&room->score);
    landtrial_add(&sum, room);
    const uint64_t expected[LANDTRIAL_MEASURES] = {
        [LANDTRIAL_CHANGES] = 1500, [LANDTRIAL_LANDED] = 100, [LANDTRIAL_WRONG_BLAME] = 13, [LANDTRIAL_WRONG_BLAME_WORST] = 13,
        [LANDTRIAL_WRONGLY_LANDED] = 11, [LANDTRIAL_WRONGLY_LANDED_WORST] = 11, [LANDTRIAL_LANDED_UNSTEADY] = 7, [LANDTRIAL_MEDIAN_S] = 31,
        [LANDTRIAL_90TH_S] = 37, [LANDTRIAL_LONGEST_S] = 41, [LANDTRIAL_SENT_BACK] = 200, [LANDTRIAL_LEFT_OVER] = 800,
        [LANDTRIAL_BUILD_WORK_S] = 23, [LANDTRIAL_BUILDS] = 17, [LANDTRIAL_RUNS] = 19,
        [LANDTRIAL_UNTOUCHED_S] = landtrial_untouched_s(&room->replay, &room->world, &room->score),
        [LANDTRIAL_GUILTY_PERMILLE] = landworld_guilty_permille(&room->world), [LANDTRIAL_OVERLAP_PERMILLE] = landworld_overlap_permille(&room->world)};
    for (uint32_t measure = 0; measure < LANDTRIAL_MEASURES; measure++) CHECK_EQ_U64(test, sum.all[measure], expected[measure]);
    CHECK(test, expected[LANDTRIAL_UNTOUCHED_S] > 0 && expected[LANDTRIAL_GUILTY_PERMILLE] > 0);
    CHECK(test, expected[LANDTRIAL_GUILTY_PERMILLE] != expected[LANDTRIAL_OVERLAP_PERMILLE]);
    room->score.landed = 0;
    landtrial_add(&sum, room);
    CHECK_EQ_U64(test, sum.all[LANDTRIAL_WORLDS_WITHOUT_LANDING], 1);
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
            {"each_measure_is_its_own_number_of_the_score", t_each_measure_is_its_own_number_of_the_score},
            {"two_seeds_are_summed_and_the_worst_is_kept", t_two_seeds_are_summed_and_the_worst_is_kept},
            {"the_four_simple_rules_are_in_their_places", t_the_four_simple_rules_are_in_their_places},
            {"a_red_main_is_measured", t_a_red_main_is_measured},
            {"a_first_build_ends_on_one_machine_before_it_is_void", t_a_first_build_ends_on_one_machine_before_it_is_void})
