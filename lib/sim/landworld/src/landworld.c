#include "lib/sim/landworld/landworld.h"

#include <string.h>

enum { HOUR_S = 3600, EDITS_MOST = 3, NEAR_PLACES = 16, PERMILLE = 1000 };
enum { STREAM_GRAPH = 1, STREAM_CHECKS, STREAM_CHANGES, STREAM_ARRIVALS };

static bool is_timing(const landworld_config *config) {
    if (config->check_least_s > config->check_most_s || config->check_most_s > UINT16_MAX) return false;
    return config->build_fixed_s <= HOUR_S && config->changes_an_hour > 0 && config->changes_an_hour <= HOUR_S;
}

static bool is_config(const landworld_config *config) {
    if (config->packages == 0 || config->packages > LANDWORLD_PACKAGES || config->uses_most > LANDWORLD_PACKAGES) return false;
    if (config->checks > LANDWORLD_CHECKS || config->changes > LANDWORLD_CHANGES) return false;
    if (config->machines == 0 || config->machines > LANDWORLD_MACHINES) return false;
    return is_timing(config);
}

static simrng_t stream_of(const landworld_plan *plan, uint64_t label) {
    simrng_t stream;
    simrng_seed(&stream, plan->config.seed);
    simrng_split(&stream, label, &stream);
    return stream;
}

static uint64_t some_packages(simrng_t *stream, uint64_t draws, uint32_t below) {
    uint64_t packages = 0;
    for (uint64_t draw = 0; draw < draws; draw++) packages |= 1ull << simrng_below(stream, below);
    return packages;
}

static void invent_graph(landworld_plan *plan) {
    simrng_t stream = stream_of(plan, STREAM_GRAPH);
    for (uint32_t package = 1; package < plan->config.packages; package++) {
        uint64_t draws = simrng_below(&stream, plan->config.uses_most + 1ull);
        plan->uses[package] = some_packages(&stream, draws, package);
    }
}

static void invent_checks(landworld_plan *plan) {
    simrng_t stream = stream_of(plan, STREAM_CHECKS);
    uint32_t range_s = plan->config.check_most_s - plan->config.check_least_s + 1u;
    for (uint32_t check = 0; check < plan->config.checks; check++) {
        plan->checks[check].package = simrng_below(&stream, plan->config.packages) & UINT16_MAX;
        plan->checks[check].run_s = (plan->config.check_least_s + simrng_below(&stream, range_s)) & UINT16_MAX;
    }
}

static void invent_changes(landworld_plan *plan) {
    simrng_t stream = stream_of(plan, STREAM_CHANGES);
    simrng_t arrivals = stream_of(plan, STREAM_ARRIVALS);
    uint32_t now_s = 0;
    for (uint32_t change = 0; change < plan->config.changes; change++) {
        uint64_t draws = 1u + simrng_below(&stream, EDITS_MOST);
        plan->changes[change].edits = some_packages(&stream, draws, plan->config.packages);
        do now_s++;
        while (simrng_below(&arrivals, HOUR_S) >= plan->config.changes_an_hour);
        plan->changes[change].arrives_s = now_s;
    }
}

bool landworld_invent(landworld_plan *plan, const landworld_config *config) {
    memset(plan, 0, sizeof *plan);
    if (!is_config(config)) return false;
    plan->config = *config;
    invent_graph(plan);
    invent_checks(plan);
    invent_changes(plan);
    return true;
}

static uint64_t packages_with_checks(const landworld_plan *plan) {
    uint64_t packages = 0;
    for (uint32_t check = 0; check < plan->config.checks; check++) packages |= 1ull << plan->checks[check].package;
    return packages;
}

uint32_t landworld_overlap_permille(const landworld *world) {
    uint64_t checked = packages_with_checks(world->plan);
    uint32_t pairs = 0;
    uint32_t common = 0;
    for (uint32_t later = 1; later < world->plan->config.changes; later++) {
        uint32_t first = later > NEAR_PLACES ? later - NEAR_PLACES : 0;
        for (uint32_t earlier = first; earlier < later; earlier++) {
            pairs++;
            if ((world->touched[earlier] & world->touched[later] & checked) != 0) common++;
        }
    }
    return pairs == 0 ? 0 : common * PERMILLE / pairs;
}

static bool is_plan(const landworld_plan *plan) {
    if (!is_config(&plan->config)) return false;
    for (uint32_t package = 0; package < plan->config.packages; package++) {
        if (plan->uses[package] >> package != 0) return false;
    }
    for (uint32_t check = 0; check < plan->config.checks; check++) {
        if (plan->checks[check].package >= plan->config.packages) return false;
    }
    for (uint32_t change = 0; change < plan->config.changes; change++) {
        if (plan->changes[change].edits >> (plan->config.packages - 1u) > 1u) return false;
    }
    return true;
}

static void find_touched(landworld *world) {
    for (uint32_t change = 0; change < world->plan->config.changes; change++) {
        uint64_t touched = world->plan->changes[change].edits;
        for (uint32_t package = 0; package < world->plan->config.packages; package++) {
            if ((world->plan->uses[package] & touched) != 0) touched |= 1ull << package;
        }
        world->touched[change] = touched;
        world->numbers[change] = simrng_u64(&world->random);
    }
}

bool landworld_start(landworld *world, const landworld_plan *plan) {
    memset(world, 0, sizeof *world);
    if (!is_plan(plan)) return false;
    world->plan = plan;
    simrng_seed(&world->random, plan->config.seed);
    find_touched(world);
    world->moves[0].digest = simrng_u64(&world->random);
    world->move_count = 1;
    return true;
}

bool landworld_advance(landworld *world, uint32_t now_s) {
    if (now_s < world->now_s) return false;
    world->now_s = now_s;
    return true;
}

static bool has_arrived(const landworld *world, uint32_t change) {
    return change < world->plan->config.changes && world->plan->changes[change].arrives_s <= world->now_s;
}

uint32_t landworld_open(const landworld *world, uint16_t *changes, uint32_t capacity) {
    uint32_t count = 0;
    for (uint16_t change = 0; change < world->plan->config.changes; change++) {
        if (!has_arrived(world, change) || world->in_main[change]) continue;
        if (count < capacity) changes[count] = change;
        count++;
    }
    return count;
}

bool landworld_is_stack(const landworld *world, const landworld_stack *stack) {
    if (stack->count > LANDWORLD_STACK) return false;
    for (uint32_t place = 0; place < stack->count; place++) {
        if (!has_arrived(world, stack->changes[place]) || world->in_main[stack->changes[place]]) return false;
        for (uint32_t before = 0; before < place; before++) {
            if (stack->changes[before] == stack->changes[place]) return false;
        }
    }
    return true;
}

landworld_rc landworld_move_main(landworld *world, const landworld_stack *stack, uint64_t digest) {
    if (!landworld_is_stack(world, stack)) return LANDWORLD_E_STACK;
    if (world->move_count == LANDWORLD_MOVES) return LANDWORLD_E_FULL;
    for (uint32_t place = 0; place < stack->count; place++) {
        world->main[world->main_count] = stack->changes[place];
        world->main_count++;
        world->in_main[stack->changes[place]] = true;
    }
    world->moves[world->move_count] = (landworld_move){digest, world->now_s, world->main_count};
    world->move_count++;
    return LANDWORLD_OK;
}
