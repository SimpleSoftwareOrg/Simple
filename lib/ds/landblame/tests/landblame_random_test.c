#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landblame/landblame.h"
#include "lib/ds/landblame/tests/landblame_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { STACKS = 10000, SEED = 983, CHANGES = LANDBLAME_STEPS, GUILTY_ONE_IN = 12, PAIR_ONE_IN = 3, BROKEN_ONE_IN = 8, MENDS_ONE_IN = 6 };
enum { TREES = 7, SEVEN_TIMES_THREE = 21, SEVEN_TIMES_EIGHT = 56, KINDS = LANDBLAME_MAIN + 1 };

typedef struct truth {
    bool guilty[CHANGES];
    uint32_t mends[CHANGES];
    uint32_t pair[2];
} truth;

static uint32_t below(simrng_t *random, uint32_t limit) {
    return (uint32_t)simrng_below(random, limit);
}

static truth random_truth(simrng_t *random, uint32_t count) {
    truth facts = {.guilty = {below(random, BROKEN_ONE_IN) == 0}};
    for (uint32_t change = 1; change < count; change++) {
        facts.guilty[change] = below(random, GUILTY_ONE_IN) == 0;
        facts.mends[change] = below(random, MENDS_ONE_IN) == 0 ? below(random, change) : change;
    }
    if (count > 2 && below(random, PAIR_ONE_IN) == 0) {
        facts.pair[0] = 1 + below(random, count - 2);
        facts.pair[1] = facts.pair[0] + 1 + below(random, count - 1 - facts.pair[0]);
    }
    return facts;
}

static bool holds(uint32_t tree, uint32_t change) {
    return (tree >> change & 1u) != 0;
}

static bool is_mended(const truth *facts, uint32_t tree, uint32_t change) {
    for (uint32_t later = change + 1; later < CHANGES; later++) {
        if (holds(tree, later) && facts->mends[later] == change) return true;
    }
    return false;
}

static bool is_red(const truth *facts, uint32_t tree) {
    if (facts->pair[1] != 0 && holds(tree, facts->pair[0]) && holds(tree, facts->pair[1])) return true;
    for (uint32_t change = 0; change < CHANGES; change++) {
        if (holds(tree, change) && facts->guilty[change] && !is_mended(facts, tree, change)) return true;
    }
    return false;
}

static uint32_t stack_to(uint32_t step) {
    return (UINT32_C(2) << step) - 1u;
}

static uint32_t alone(uint32_t step) {
    return UINT32_C(1) << step | 1u;
}

static bool is_right_step(const truth *facts, landblame_answer answer) {
    if (answer.step == 0 || !is_red(facts, stack_to(answer.step)) || is_red(facts, stack_to(answer.step - 1))) return false;
    if (answer.kind == LANDBLAME_CHANGE) return is_red(facts, alone(answer.step));
    return answer.kind == LANDBLAME_TOGETHER && !is_red(facts, alone(answer.step));
}

static bool is_right(const truth *facts, uint32_t count, landblame_answer answer) {
    bool full_red = is_red(facts, stack_to(count - 1));
    bool main_red = is_red(facts, stack_to(0));
    if (answer.kind == LANDBLAME_UNSTEADY) return !full_red;
    if (answer.kind == LANDBLAME_MAIN) return full_red && main_red;
    return full_red && !main_red && answer.step < count && is_right_step(facts, answer);
}

static kit_world random_world(simrng_t *random) {
    uint32_t count = 1 + below(random, LANDBLAME_STEPS);
    uint32_t machines = 1 + below(random, 4);
    return (kit_world){.count = count, .machines = machines, .needed_reds = below(random, 2) == 0 ? 3 : 8};
}

static void put_steady(kit_world *world, const truth *facts) {
    for (uint32_t step = 0; step < world->count; step++) {
        world->step_red[step] = is_red(facts, stack_to(step)) ? KIT_ALWAYS : 0;
        world->alone_red[step] = is_red(facts, alone(step)) ? KIT_ALWAYS : 0;
    }
}

static void put_unsteady(kit_world *world, simrng_t *random) {
    uint32_t least = below(random, KIT_ALWAYS + 1);
    for (uint32_t step = 0; step < world->count; step++) {
        world->step_red[step] = (uint8_t)(least + below(random, KIT_ALWAYS + 1 - least));
        world->alone_red[step] = (uint8_t)(least + below(random, KIT_ALWAYS + 1 - least));
    }
}

static uint32_t larger(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

static landblame_kind steady_verdict(simrng_t *random, uint32_t *wrong) {
    kit_world world = random_world(random);
    truth facts = random_truth(random, world.count);
    landblame_answer answer;
    put_steady(&world, &facts);
    answer = landblame_kit_ask(&world, random).answer;
    if (!is_right(&facts, world.count, answer)) (*wrong)++;
    return answer.kind;
}

static void t_every_verdict_on_steady_faults_is_right(ctest_t *test) {
    simrng_t random;
    uint32_t seen[KINDS] = {0};
    uint32_t wrong = 0;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < STACKS; index++) {
        landblame_kind kind = steady_verdict(&random, &wrong);
        seen[kind]++;
    }
    CHECK_EQ_U64(test, wrong, 0);
    for (uint32_t kind = LANDBLAME_CHANGE; kind < KINDS; kind++) CHECK(test, seen[kind] >= 100);
}

static void t_any_answers_end_after_at_most_7_trees(ctest_t *test) {
    simrng_t random;
    uint32_t most_runs[2] = {0};
    uint32_t most_trees = 0;
    uint32_t without_verdict = 0;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < STACKS; index++) {
        kit_world world = random_world(&random);
        uint32_t *most = &most_runs[world.needed_reds / LANDBLAME_MOST_REDS];
        kit_result result;
        put_unsteady(&world, &random);
        result = landblame_kit_ask(&world, &random);
        if (result.answer.kind < LANDBLAME_CHANGE) without_verdict++;
        most_trees = larger(most_trees, result.trees);
        *most = larger(*most, result.runs);
    }
    CHECK_EQ_U64(test, without_verdict, 0);
    CHECK_EQ_U64(test, most_trees, TREES);
    CHECK(test, most_runs[0] > SEVEN_TIMES_THREE / 2);
    CHECK(test, most_runs[0] <= SEVEN_TIMES_THREE);
    CHECK(test, most_runs[1] > SEVEN_TIMES_THREE);
    CHECK(test, most_runs[1] <= SEVEN_TIMES_EIGHT);
}

CTEST_SUITE("landblame_random",
            {"every_verdict_on_steady_faults_is_right", t_every_verdict_on_steady_faults_is_right},
            {"any_answers_end_after_at_most_7_trees", t_any_answers_end_after_at_most_7_trees})
