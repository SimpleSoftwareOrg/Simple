#include "ctest/ctest.h"
#include "tools/landtrial/landtrial.h"

enum { THREE = 3, BROKEN_S = 1000, MENDED_S = 4000, ENDS_S = 9000 };
enum { LANDS = 0, TOUCHES, BLAMED, GUILTY, BEFORE, CHANGES, OUTSIDE = CHANGES, MEND };

static landworld_plan g_plan;
static landworld g_world;
static landworld g_replay;
static landscore g_score;

static void set_plan(void) {
    g_plan = (landworld_plan){.added = 2};
    g_plan.config = (landworld_config){.seed = 7, .packages = THREE, .checks = THREE, .changes = CHANGES, .changes_an_hour = 1, .machines = 1};
    for (uint16_t check = 0; check < THREE; check++) g_plan.checks[check] = (landworld_check){.package = check, .run_s = 1};
    g_plan.changes[LANDS] = (landworld_change){.edits = 2, .arrives_s = 500};
    g_plan.changes[TOUCHES] = (landworld_change){.edits = 1, .arrives_s = 500};
    g_plan.changes[BLAMED] = (landworld_change){.edits = 4, .arrives_s = 3000};
    g_plan.changes[GUILTY] = (landworld_change){.edits = 4, .arrives_s = 500};
    g_plan.changes[BEFORE] = (landworld_change){.edits = 2, .arrives_s = 100};
    g_plan.changes[OUTSIDE] = (landworld_change){.edits = 1, .arrives_s = BROKEN_S, .effect = LANDWORLD_BREAKS_UNTIL, .partner = MEND, .outside = true};
    g_plan.changes[MEND] = (landworld_change){.edits = 1, .arrives_s = MENDED_S, .outside = true};
}

static void land(ctest_t *test, uint16_t change, uint32_t now_s) {
    const landworld_stack stack = {.changes = {change}, .count = 1};
    CHECK(test, landworld_advance(&g_world, now_s));
    CHECK(test, landscore_landed(&g_score, &g_world, &stack));
    CHECK_EQ_U64(test, landworld_move_main(&g_world, &stack, now_s), LANDWORLD_OK);
}

static void t_only_waits_while_main_is_red_and_the_red_is_not_touched_count(ctest_t *test) {
    set_plan();
    g_score = (landscore){.landed = 0};
    CHECK(test, landworld_start(&g_world, &g_plan));
    land(test, BEFORE, 900);
    land(test, LANDS, 1600);
    CHECK(test, landworld_advance(&g_world, 3500));
    CHECK(test, landscore_sent_back(&g_score, &g_world, BLAMED));
    CHECK_EQ_U64(test, g_score.wrongly_sent_back, 1);
    land(test, TOUCHES, 5000);
    CHECK(test, landworld_advance(&g_world, ENDS_S));
    CHECK_EQ_U64(test, landtrial_untouched_s(&g_replay, &g_world, &g_score), 600 + 1000);
    g_score.fates[GUILTY] = LANDSCORE_SENT_BACK;
    CHECK_EQ_U64(test, landtrial_untouched_s(&g_replay, &g_world, &g_score), 600 + 1000);
    CHECK_EQ_U64(test, g_replay.main_count, g_world.main_count);
}

static void t_a_red_main_that_nobody_mends_counts_to_the_end(ctest_t *test) {
    set_plan();
    g_plan.changes[MEND].arrives_s = ENDS_S + 1;
    g_score = (landscore){.fates = {[LANDS] = LANDSCORE_WRONGLY_SENT_BACK}};
    CHECK(test, landworld_start(&g_world, &g_plan) && landworld_advance(&g_world, ENDS_S));
    CHECK_EQ_U64(test, landtrial_untouched_s(&g_replay, &g_world, &g_score), ENDS_S - BROKEN_S);
}

CTEST_SUITE("landtrial_untouched",
            {"only_waits_while_main_is_red_and_the_red_is_not_touched_count", t_only_waits_while_main_is_red_and_the_red_is_not_touched_count},
            {"a_red_main_that_nobody_mends_counts_to_the_end", t_a_red_main_that_nobody_mends_counts_to_the_end})
