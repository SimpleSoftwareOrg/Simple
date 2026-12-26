#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/landworld/tests/landworld_kit.h"

enum { WORLDS = 20, STEPS = 60, HOURS_MOST = 60, HOURS_LEAST = 45, HOUR_S = 3600 };

static const landworld_config big = {.seed = 1, .packages = 64, .uses_most = 2, .checks = 1024, .check_least_s = 5,
                                     .check_most_s = 90, .changes = 512, .changes_an_hour = 10, .machines = 8,
                                     .build_fixed_s = 30};
static landworld_plan other_plan;
static landworld other_world;

static bool reaches(uint32_t package, uint64_t edits) {
    uint64_t seen = 1ull << package;
    for (uint32_t step = 0; step < LANDWORLD_PACKAGES; step++) {
        for (uint32_t each = 0; each < LANDWORLD_PACKAGES; each++) {
            if ((seen >> each & 1u) != 0) seen |= kit_plan.uses[each];
        }
    }
    return (seen & edits) != 0;
}

static uint32_t wrongly_touched(void) {
    uint32_t wrong = 0;
    for (uint32_t change = 0; change < kit_plan.config.changes; change++) {
        for (uint32_t package = 0; package < kit_plan.config.packages; package++) {
            bool touched = (kit_world.touched[change] >> package & 1u) != 0;
            if (touched != reaches(package, kit_plan.changes[change].edits)) wrong++;
        }
    }
    return wrong;
}

static void t_invented_changes_touch_exactly_what_reaches_them(ctest_t *test) {
    landworld_config config = big;
    config.changes = LANDWORLD_PACKAGES;
    for (config.seed = 1; config.seed <= WORLDS; config.seed++) {
        CHECK(test, landworld_invent(&kit_plan, &config));
        CHECK(test, landworld_start(&kit_world, &kit_plan));
        CHECK_EQ_U64(test, wrongly_touched(), 0);
    }
}

static uint32_t bits_of(uint64_t set) {
    uint32_t count = 0;
    for (; set != 0; set &= set - 1u) count++;
    return count;
}

static void t_invented_changes_come_one_by_one_at_the_asked_rate(ctest_t *test) {
    CHECK(test, landworld_invent(&kit_plan, &big));
    for (uint32_t change = 1; change < big.changes; change++) {
        CHECK(test, kit_plan.changes[change - 1u].arrives_s < kit_plan.changes[change].arrives_s);
    }
    CHECK(test, kit_plan.changes[big.changes - 1u].arrives_s > HOURS_LEAST * HOUR_S);
    CHECK(test, kit_plan.changes[big.changes - 1u].arrives_s < HOURS_MOST * HOUR_S);
}

static void t_an_invented_world_keeps_to_its_config(ctest_t *test) {
    uint32_t edits[4] = {0};
    CHECK(test, landworld_invent(&kit_plan, &big));
    for (uint32_t change = 0; change < big.changes; change++) edits[bits_of(kit_plan.changes[change].edits) & 3u]++;
    for (uint32_t check = 0; check < big.checks; check++) {
        CHECK(test, kit_plan.checks[check].run_s >= big.check_least_s && kit_plan.checks[check].run_s <= big.check_most_s);
    }
    CHECK_EQ_U64(test, edits[0], 0);
    CHECK(test, edits[1] > 100 && edits[2] > 100 && edits[3] > 100);
}

static bool step(landworld *world, uint64_t draw, landworld_answer *answer) {
    landworld_order order = {.machine = draw % 8u, .slots = 4};
    uint16_t open[LANDWORLD_STACK];
    uint32_t count;
    if (!landworld_advance(world, world->now_s + 1000u)) return false;
    count = landworld_open(world, open, LANDWORLD_STACK);
    order.stack = kit_stack(count < 4u ? count : 4u, open);
    if (landworld_build(world, &order, answer) != LANDWORLD_OK) return false;
    landworld_keep(world, answer);
    return draw % 3u != 0 || landworld_move_main(world, &order.stack, draw) == LANDWORLD_OK;
}

static void t_the_same_seed_gives_the_same_world_and_the_same_answers(ctest_t *test) {
    static landworld_answer first;
    static landworld_answer second;
    landworld_config other = big;
    simrng_t random;
    simrng_seed(&random, 5);
    CHECK(test, landworld_invent(&kit_plan, &big) && landworld_invent(&other_plan, &big));
    CHECK_EQ_MEM(test, &kit_plan, sizeof kit_plan, &other_plan, sizeof other_plan);
    CHECK(test, landworld_start(&kit_world, &kit_plan) && landworld_start(&other_world, &kit_plan));
    for (uint32_t count = 0; count < STEPS; count++) {
        uint64_t draw = simrng_u64(&random);
        CHECK(test, step(&kit_world, draw, &first) && step(&other_world, draw, &second));
        CHECK_EQ_MEM(test, &first, sizeof first, &second, sizeof second);
    }
    CHECK_EQ_MEM(test, &kit_world, sizeof kit_world, &other_world, sizeof other_world);
    other.seed = 2;
    CHECK(test, landworld_invent(&other_plan, &other));
    CHECK(test, memcmp(kit_plan.uses, other_plan.uses, sizeof kit_plan.uses) != 0);
}

static void t_the_share_of_pairs_with_a_common_check(ctest_t *test) {
    kit_plan_small();
    kit_plan.config.changes = 3;
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, landworld_overlap_permille(&kit_world), 1000);
    kit_plan.config.changes = 4;
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, landworld_overlap_permille(&kit_world), 500);
    kit_plan.config.changes = 1;
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, landworld_overlap_permille(&kit_world), 0);
    kit_plan_small();
    for (uint32_t change = 0; change < 18; change++) kit_plan.changes[change].edits = 1u << KIT_ASIDE;
    kit_plan.changes[0].edits = 1u << KIT_BOTTOM;
    kit_plan.changes[17].edits = 1u << KIT_BOTTOM;
    kit_plan.config.changes = 18;
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, landworld_overlap_permille(&kit_world), 120 * 1000 / 152);
    kit_plan.config.checks = KIT_ASIDE;
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, landworld_overlap_permille(&kit_world), 0);
}

CTEST_SUITE("landworld_random",
            {"invented_changes_touch_exactly_what_reaches_them", t_invented_changes_touch_exactly_what_reaches_them},
            {"invented_changes_come_one_by_one_at_the_asked_rate", t_invented_changes_come_one_by_one_at_the_asked_rate},
            {"an_invented_world_keeps_to_its_config", t_an_invented_world_keeps_to_its_config},
            {"the_same_seed_gives_the_same_world_and_the_same_answers",
             t_the_same_seed_gives_the_same_world_and_the_same_answers},
            {"the_share_of_pairs_with_a_common_check", t_the_share_of_pairs_with_a_common_check})
