#include "lib/sim/landworld/landscore.h"

#include "lib/sim/landworld/src/landworld_inside.h"

enum { HALF = 50, MOST = 90, ALL = 100 };

static bool makes_red(const landworld *world, const landworld_stack *stack) {
    const landworld_stack nothing = {.count = 0};
    landworld_truth after;
    landworld_find(world, stack, &after);
    for (uint32_t check = 0; check < world->plan->config.checks; check++) {
        if (landworld_has(after.red, check) && !landworld_red(world, &nothing, check)) return true;
    }
    return false;
}

static bool is_new(const landscore *score, const landworld *world, const landworld_stack *stack) {
    if (!landworld_is_stack(world, stack)) return false;
    for (uint32_t place = 0; place < stack->count; place++) {
        if (score->fates[stack->changes[place]] != LANDSCORE_NOTHING) return false;
    }
    return true;
}

static void add_wait(landscore *score, const landworld *world, uint32_t change) {
    uint32_t wait_s = world->now_s - world->plan->changes[change].arrives_s;
    uint32_t place = score->wait_count++;
    for (; place > 0 && score->waits_s[place - 1u] > wait_s; place--) score->waits_s[place] = score->waits_s[place - 1u];
    score->waits_s[place] = wait_s;
}

bool landscore_landed(landscore *score, const landworld *world, const landworld_stack *stack) {
    if (!is_new(score, world, stack)) return false;
    if (makes_red(world, stack)) score->wrong_landings++;
    for (uint32_t place = 0; place < stack->count; place++) {
        uint16_t change = stack->changes[place];
        score->fates[change] = LANDSCORE_LANDED;
        score->landed++;
        if (world->plan->changes[change].effect == LANDWORLD_UNSTEADIES) score->landed_unsteady++;
        add_wait(score, world, change);
    }
    return true;
}

bool landscore_sent_back(landscore *score, const landworld *world, uint16_t change) {
    const landworld_stack alone = {.changes = {change}, .count = 1};
    if (!is_new(score, world, &alone)) return false;
    bool right = makes_red(world, &alone);
    score->fates[change] = right ? LANDSCORE_SENT_BACK : LANDSCORE_WRONGLY_SENT_BACK;
    score->sent_back++;
    if (!right) score->wrongly_sent_back++;
    return true;
}

void landscore_built(landscore *score, const landworld_answer *answer) {
    score->builds++;
    score->build_work_s += answer->work_s;
}

void landscore_ran(landscore *score, const landworld_answer *answer) {
    score->runs++;
    score->run_work_s += answer->work_s;
}

static uint32_t wait_of(const landscore *score, uint32_t percent) {
    return score->wait_count == 0 ? 0 : score->waits_s[(score->wait_count * percent + ALL - 1u) / ALL - 1u];
}

static void count_rest(landscore *score, const landworld *world, uint32_t change) {
    const landworld_change *row = &world->plan->changes[change];
    if (score->fates[change] == LANDSCORE_WRONGLY_SENT_BACK) add_wait(score, world, change);
    if (score->fates[change] != LANDSCORE_NOTHING || row->outside || row->arrives_s > world->now_s) return;
    if (row->leaves_s != 0 && row->leaves_s <= world->now_s) score->taken_back++;
    else score->left_over++;
}

void landscore_end(landscore *score, const landworld *world) {
    for (uint32_t change = 0; change < world->plan->config.changes + world->plan->added; change++) count_rest(score, world, change);
    score->wait_median_s = wait_of(score, HALF);
    score->wait_90th_s = wait_of(score, MOST);
    score->wait_longest_s = wait_of(score, ALL);
    if (score->landed == 0) return;
    score->builds_each_permille = (uint64_t)score->builds * LANDWORLD_PERMILLE / score->landed;
    score->build_work_each_s = score->build_work_s / score->landed;
}
