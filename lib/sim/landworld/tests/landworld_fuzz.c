#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/sim/landworld/landworld.h"

enum { HEAD = 10, STEP = 5, STACK_MASK = 3, SPREAD = 40 };

static landworld_plan g_plan;
static landworld g_world;
static landworld_answer g_answer;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landworld_config config_of(const uint8_t *data) {
    return (landworld_config){.seed = data[0], .packages = data[1] % 70u, .uses_most = data[2] % 4u, .checks = data[3],
                              .check_least_s = data[4], .check_most_s = data[4] + data[5] % 32u, .changes = data[6],
                              .changes_an_hour = 1800, .machines = data[7] % 9u, .build_fixed_s = data[8]};
}

static bool start(const uint8_t *data) {
    const landworld_config config = config_of(data);
    if (!landworld_invent(&g_plan, &config)) return false;
    g_plan.uses[data[9] % LANDWORLD_PACKAGES] ^= data[9] / LANDWORLD_PACKAGES;
    if (landworld_start(&g_world, &g_plan)) return true;
    require(data[9] >= LANDWORLD_PACKAGES);
    return false;
}

static void build(const landworld_order *order) {
    landworld_rc rc = landworld_build(&g_world, order, &g_answer);
    bool known = order->slots > 0 && order->machine < g_plan.config.machines;
    if (!landworld_is_stack(&g_world, &order->stack)) known = false;
    require((rc == LANDWORLD_OK) == known);
    if (!known) return;
    require(g_answer.time_s >= g_plan.config.build_fixed_s && g_answer.seen == g_plan.config.checks);
    landworld_keep(&g_world, &g_answer);
    require(landworld_build(&g_world, order, &g_answer) == LANDWORLD_OK && g_answer.work_s == 0);
}

static void land(const landworld_stack *stack, uint8_t check) {
    const landworld_stack none = {.count = 0};
    uint64_t key = landworld_key(&g_world, stack, check);
    uint32_t open = landworld_open(&g_world, NULL, 0);
    if (landworld_move_main(&g_world, stack, check) != LANDWORLD_OK) return;
    require(landworld_key(&g_world, &none, check) == key);
    require(landworld_open(&g_world, NULL, 0) + stack->count == open);
    require(g_world.moves[g_world.move_count - 1u].change_count == g_world.main_count);
}

static void step(const uint8_t *data) {
    landworld_order order = {.machine = data[0] >> 5, .slots = data[0] >> 2 & 7u};
    order.stack.count = data[0] & STACK_MASK;
    for (uint32_t place = 0; place < order.stack.count; place++) order.stack.changes[place] = data[1u + place];
    require(landworld_advance(&g_world, g_world.now_s + data[4] % SPREAD));
    if (data[4] < 200u) build(&order);
    else land(&order.stack, data[4]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEAD || !start(data)) return 0;
    for (size_t offset = HEAD; offset + STEP <= size; offset += STEP) step(data + offset);
    return 0;
}
