#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/landworld/src/landworld_inside.h"

enum { EACH_CHECK = LANDWORLD_CHECKS };

typedef struct work {
    const landworld_order *order;
    landworld_answer *answer;
    uint32_t only;
    landworld_truth truth;
} work;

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

static landworld_rc open_work(const landworld *world, work *now) {
    landworld_health health;
    memset(now->answer, 0, sizeof *now->answer);
    if (!landworld_is_stack(world, &now->order->stack)) return LANDWORLD_E_STACK;
    if (now->order->slots == 0 || now->order->machine >= world->plan->config.machines) return LANDWORLD_E_ORDER;
    health = world->plan->config.faults.machines[now->order->machine];
    if (health == LANDWORLD_FAILING) now->answer->end = LANDWORLD_MACHINE_FAILED;
    if (health == LANDWORLD_SILENT) now->answer->end = LANDWORLD_NO_END;
    now->answer->required = now->only == EACH_CHECK ? world->plan->config.checks : 1u;
    return LANDWORLD_OK;
}

static bool says_red(landworld *world, const work *now, uint32_t check) {
    const landworld_faults *faults = &world->plan->config.faults;
    bool sick = faults->machines[now->order->machine] == LANDWORLD_SICK;
    if (landworld_has(now->truth.red, check)) return true;
    if (sick && faults->sick_one_in != 0 && check % faults->sick_one_in == 0) return true;
    if (!world->plan->checks[check].unsteady && !landworld_has(now->truth.unsteady, check)) return false;
    return simrng_below(&world->random, faults->unsteady_runs) < faults->unsteady_reds;
}

static void do_check(landworld *world, work *now, uint32_t check) {
    landworld_answer *answer = now->answer;
    uint32_t run_s = world->plan->checks[check].run_s;
    bool each = now->only == EACH_CHECK;
    if (each ? is_kept(world, check, answer->keys[world->plan->checks[check].package]) : check != now->only) return;
    answer->work_s += run_s;
    if (run_s > answer->time_s) answer->time_s = run_s;
    if (says_red(world, now, check)) {
        if (answer->reds < LANDWORLD_REDS) answer->red[answer->reds] = landworld_index(check, world->plan->config.checks);
        answer->reds++;
    } else if (each) {
        landworld_put(answer->green, check);
    }
}

static void close_answer(const landworld *world, const work *now) {
    landworld_answer *answer = now->answer;
    uint32_t shared_s = answer->work_s / now->order->slots + (answer->work_s % now->order->slots != 0);
    if (shared_s > answer->time_s) answer->time_s = shared_s;
    answer->time_s += world->plan->config.build_fixed_s;
    answer->seen = answer->required;
}

static landworld_rc do_work(landworld *world, work *now) {
    landworld_rc rc = open_work(world, now);
    if (rc != LANDWORLD_OK || now->answer->end != LANDWORLD_DONE) return rc;
    landworld_find(world, &now->order->stack, &now->truth);
    for (uint32_t package = 0; package < world->plan->config.packages; package++) {
        now->answer->keys[package] = key_of_package(world, &now->order->stack, package);
    }
    for (uint32_t check = 0; check < world->plan->config.checks; check++) do_check(world, now, check);
    close_answer(world, now);
    return LANDWORLD_OK;
}

landworld_rc landworld_build(landworld *world, const landworld_order *order, landworld_answer *answer) {
    work now = {.order = order, .answer = answer, .only = EACH_CHECK};
    return do_work(world, &now);
}

landworld_rc landworld_run(landworld *world, const landworld_order *order, uint32_t check, landworld_answer *answer) {
    work now = {.order = order, .answer = answer, .only = check};
    return check < world->plan->config.checks ? do_work(world, &now) : LANDWORLD_E_ORDER;
}

void landworld_keep(landworld *world, const landworld_answer *answer) {
    for (uint32_t check = 0; check < world->plan->config.checks; check++) {
        uint64_t key = answer->keys[world->plan->checks[check].package];
        if (!landworld_has(answer->green, check) || is_kept(world, check, key)) continue;
        if (world->key_counts[check] >= LANDWORLD_KEYS) world->lost_keys++;
        world->green_keys[check][world->key_counts[check] % LANDWORLD_KEYS] = key;
        world->key_counts[check]++;
    }
}
