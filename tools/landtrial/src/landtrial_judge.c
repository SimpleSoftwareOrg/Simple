#include "tools/landtrial/landtrial.h"

enum { CHANGES_FOR_ONE_BLAME = 200, WORK_MOST = 5, WORK_OF = 4 };

void landtrial_add(landtrial_sum *sum, landtrial_room *room) {
    const landscore *score = &room->score;
    const uint64_t values[LANDTRIAL_MEASURES] = {
        [LANDTRIAL_CHANGES] = (uint64_t)score->landed + score->sent_back + score->taken_back + score->left_over,
        [LANDTRIAL_LANDED] = score->landed, [LANDTRIAL_WORLDS_WITHOUT_LANDING] = score->landed == 0 ? 1u : 0,
        [LANDTRIAL_WRONG_BLAME] = score->wrongly_sent_back, [LANDTRIAL_WRONGLY_LANDED] = score->wrong_landings,
        [LANDTRIAL_LANDED_UNSTEADY] = score->landed_unsteady, [LANDTRIAL_MEDIAN_S] = score->wait_median_s,
        [LANDTRIAL_90TH_S] = score->wait_90th_s, [LANDTRIAL_LONGEST_S] = score->wait_longest_s, [LANDTRIAL_SENT_BACK] = score->sent_back,
        [LANDTRIAL_LEFT_OVER] = score->left_over, [LANDTRIAL_BUILD_WORK_S] = score->build_work_s, [LANDTRIAL_BUILDS] = score->builds,
        [LANDTRIAL_RUNS] = score->runs, [LANDTRIAL_UNTOUCHED_S] = landtrial_untouched_s(&room->replay, &room->world, score),
        [LANDTRIAL_GUILTY_PERMILLE] = landworld_guilty_permille(&room->world), [LANDTRIAL_OVERLAP_PERMILLE] = landworld_overlap_permille(&room->world)};
    for (uint32_t measure = 0; measure < LANDTRIAL_MEASURES; measure++) sum->all[measure] += values[measure];
    if (score->wrongly_sent_back > sum->all[LANDTRIAL_WRONG_BLAME_WORST]) sum->all[LANDTRIAL_WRONG_BLAME_WORST] = score->wrongly_sent_back;
    if (score->wrong_landings > sum->all[LANDTRIAL_WRONGLY_LANDED_WORST]) sum->all[LANDTRIAL_WRONGLY_LANDED_WORST] = score->wrong_landings;
}

static uint64_t wait_90th(const landtrial_sum *sum) {
    return sum->all[LANDTRIAL_WORLDS_WITHOUT_LANDING] > 0 ? UINT64_MAX : sum->all[LANDTRIAL_90TH_S];
}

static bool is_better(const landtrial_sum *one, const landtrial_sum *other) {
    const uint32_t blame = LANDTRIAL_WRONG_BLAME;
    return one->all[blame] < other->all[blame] || (one->all[blame] == other->all[blame] && wait_90th(one) < wait_90th(other));
}

uint32_t landtrial_best_simple(const landtrial_sum *rules) {
    uint32_t best = 0;
    for (uint32_t index = 1; index < LANDTRIAL_SIMPLE_RULES; index++) {
        if (is_better(&rules[index], &rules[best])) best = index;
    }
    return best;
}

uint32_t landtrial_failures(const landtrial_sum *order, const landtrial_sum *simple) {
    const uint64_t work = order->all[LANDTRIAL_BUILD_WORK_S] * simple->all[LANDTRIAL_LANDED] * WORK_OF;
    const uint64_t work_most = simple->all[LANDTRIAL_BUILD_WORK_S] * order->all[LANDTRIAL_LANDED] * WORK_MOST;
    uint32_t failures = 0;
    if (order->all[LANDTRIAL_WRONGLY_LANDED] > 0) failures |= LANDTRIAL_FAILS_LANDED;
    if (order->all[LANDTRIAL_WRONG_BLAME] * CHANGES_FOR_ONE_BLAME > order->all[LANDTRIAL_CHANGES]) failures |= LANDTRIAL_FAILS_BLAME;
    if (wait_90th(order) > wait_90th(simple)) failures |= LANDTRIAL_FAILS_WAIT;
    if (work > work_most) failures |= LANDTRIAL_FAILS_WORK;
    if (order->all[LANDTRIAL_WORLDS_WITHOUT_LANDING] > 0 || order->all[LANDTRIAL_LEFT_OVER] > 0) failures |= LANDTRIAL_FAILS_END;
    return failures;
}
