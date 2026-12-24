#include "lib/sim/landworld/landworld.h"

#include <string.h>

enum { WORD_BITS = 64 };

static uint64_t key_of_package(const landworld *world, const landworld_stack *stack, uint32_t package) {
    uint64_t key = 0;
    for (uint32_t place = 0; place < world->main_count + stack->count; place++) {
        uint32_t change = place < world->main_count ? world->main[place] : stack->changes[place - world->main_count];
        if ((world->touched[change] >> package & 1u) != 0) key += world->numbers[change];
    }
    return key;
}

uint64_t landworld_key(const landworld *world, const landworld_stack *stack, uint32_t check) {
    if (check >= world->plan->config.checks || !landworld_is_stack(world, stack)) return 0;
    return key_of_package(world, stack, world->plan->checks[check].package);
}

static bool is_kept(const landworld *world, uint32_t check, uint64_t key) {
    for (uint32_t slot = 0; slot < LANDWORLD_KEYS && slot < world->key_counts[check]; slot++) {
        if (world->green_keys[check][slot] == key) return true;
    }
    return false;
}

static landworld_rc open_answer(const landworld *world, const landworld_order *order, landworld_answer *answer) {
    memset(answer, 0, sizeof *answer);
    if (!landworld_is_stack(world, &order->stack)) return LANDWORLD_E_STACK;
    if (order->slots == 0 || order->machine >= world->plan->config.machines) return LANDWORLD_E_ORDER;
    return LANDWORLD_OK;
}

static void run_check(const landworld *world, uint32_t check, landworld_answer *answer) {
    uint32_t run_s = world->plan->checks[check].run_s;
    answer->work_s += run_s;
    if (run_s > answer->time_s) answer->time_s = run_s;
}

static void close_answer(const landworld *world, const landworld_order *order, landworld_answer *answer) {
    uint32_t shared_s = answer->work_s / order->slots + (answer->work_s % order->slots != 0);
    if (shared_s > answer->time_s) answer->time_s = shared_s;
    answer->time_s += world->plan->config.build_fixed_s;
    answer->seen = answer->required;
}

landworld_rc landworld_build(landworld *world, const landworld_order *order, landworld_answer *answer) {
    landworld_rc rc = open_answer(world, order, answer);
    if (rc != LANDWORLD_OK) return rc;
    answer->required = world->plan->config.checks;
    for (uint32_t package = 0; package < world->plan->config.packages; package++) {
        answer->keys[package] = key_of_package(world, &order->stack, package);
    }
    for (uint32_t check = 0; check < world->plan->config.checks; check++) {
        if (is_kept(world, check, answer->keys[world->plan->checks[check].package])) continue;
        run_check(world, check, answer);
        answer->green[check / WORD_BITS] |= 1ull << check % WORD_BITS;
    }
    close_answer(world, order, answer);
    return LANDWORLD_OK;
}

landworld_rc landworld_run(landworld *world, const landworld_order *order, uint32_t check, landworld_answer *answer) {
    landworld_rc rc = open_answer(world, order, answer);
    if (rc != LANDWORLD_OK) return rc;
    if (check >= world->plan->config.checks) return LANDWORLD_E_ORDER;
    answer->required = 1;
    run_check(world, check, answer);
    close_answer(world, order, answer);
    return LANDWORLD_OK;
}

void landworld_keep(landworld *world, const landworld_answer *answer) {
    for (uint32_t check = 0; check < world->plan->config.checks; check++) {
        uint64_t key = answer->keys[world->plan->checks[check].package];
        if ((answer->green[check / WORD_BITS] >> check % WORD_BITS & 1u) == 0 || is_kept(world, check, key)) continue;
        if (world->key_counts[check] >= LANDWORLD_KEYS) world->lost_keys++;
        world->green_keys[check][world->key_counts[check] % LANDWORLD_KEYS] = key;
        world->key_counts[check]++;
    }
}
