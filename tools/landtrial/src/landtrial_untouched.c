#include <string.h>

#include "tools/landtrial/landtrial.h"

static uint64_t red_packages(const landworld *replay) {
    const landworld_stack nothing = {.count = 0};
    uint64_t packages = 0;
    for (uint32_t place = 0; place < replay->main_count; place++) {
        const landworld_change *row = &replay->plan->changes[replay->main[place]];
        if (row->effect < LANDWORLD_BREAKS || !landworld_red(replay, &nothing, row->check)) continue;
        packages |= 1ull << replay->plan->checks[row->check].package;
    }
    return packages;
}

static uint64_t waited(const landworld *replay, const landscore *score, uint32_t to_s) {
    const uint64_t red = red_packages(replay);
    const landworld_plan *plan = replay->plan;
    uint64_t sum_s = 0;
    for (uint32_t change = 0; red != 0 && change < plan->config.changes + plan->added; change++) {
        const uint32_t from_s = plan->changes[change].arrives_s > replay->now_s ? plan->changes[change].arrives_s : replay->now_s;
        const bool waits = score->fates[change] == LANDSCORE_LANDED || score->fates[change] == LANDSCORE_WRONGLY_SENT_BACK;
        if (waits && !replay->in_main[change] && (replay->touched[change] & red) == 0 && from_s < to_s) sum_s += to_s - from_s;
    }
    return sum_s;
}

uint64_t landtrial_untouched_s(landworld *replay, const landworld *world, const landscore *score) {
    uint64_t sum_s = 0;
    *replay = *world;
    replay->main_count = 0;
    memset(replay->in_main, 0, sizeof replay->in_main);
    for (uint32_t move = 0; move < world->move_count; move++) {
        replay->now_s = world->moves[move].at_s;
        for (; replay->main_count < world->moves[move].change_count; replay->main_count++) replay->in_main[world->main[replay->main_count]] = true;
        sum_s += waited(replay, score, move + 1u < world->move_count ? world->moves[move + 1u].at_s : world->now_s);
    }
    return sum_s;
}
