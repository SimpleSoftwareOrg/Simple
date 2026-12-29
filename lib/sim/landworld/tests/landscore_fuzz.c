#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/sim/landworld/landscore.h"

enum { HEAD = 12, STEP = 4, SPREAD_S = 300, MOST_STEPS = 60 };

static landworld_plan g_plan;
static landworld g_world;
static landscore g_score;
static landworld_answer g_answer;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landworld_config config_of(const uint8_t *data) {
    landworld_config config = {.seed = data[0], .packages = 1u + data[1] % 20u, .uses_most = 2, .checks = 2u + data[2],
                               .check_most_s = 60, .changes = data[3], .changes_an_hour = 600, .machines = 4};
    config.faults = (landworld_faults){.breaks_permille = data[4], .breaks_with_permille = data[5], .unsteadies_permille = data[6],
                                       .unsteady_checks_permille = data[7], .unsteady_reds = 3, .unsteady_runs = 11,
                                       .taken_back_permille = data[8], .taken_back_within_s = 900, .main_breaks = data[9] % 3u,
                                       .main_breaks_at_s = data[10] * 8u, .main_mended_after_s = 600, .sick_one_in = 5};
    config.faults.main_mended_outside = data[11] % 2u != 0;
    config.faults.repair_of_nothing = config.faults.main_breaks > 0 && data[11] % 4u > 1u;
    for (uint32_t machine = 0; machine < 4; machine++) config.faults.machines[machine] = (landworld_health)machine;
    return config;
}

static landworld_stack first_open(uint32_t count) {
    landworld_stack stack = {.count = landworld_open(&g_world, NULL, 0)};
    if (stack.count > count) stack.count = count;
    require(landworld_open(&g_world, stack.changes, stack.count) >= stack.count);
    require(landworld_is_stack(&g_world, &stack));
    return stack;
}

static void build(const landworld_order *order) {
    require(landworld_build(&g_world, order, &g_answer) == LANDWORLD_OK);
    for (uint32_t index = 0; index < g_answer.reds && index < LANDWORLD_REDS; index++) require(g_answer.red[index] < g_plan.config.checks);
    if (order->machine < LANDWORLD_FAILING) require(g_answer.seen == g_answer.required);
    else require(g_answer.seen == 0 && g_answer.end != LANDWORLD_DONE);
    landworld_keep(&g_world, &g_answer);
    landscore_built(&g_score, &g_answer);
}

static void step(const uint8_t *data) {
    const landworld_order order = {.stack = first_open(data[1] % 17u), .machine = data[2] % 4u, .slots = 1u + data[2]};
    require(landworld_advance(&g_world, g_world.now_s + data[3] % SPREAD_S));
    if (data[0] % 3u == 0) build(&order);
    if (data[0] % 3u == 1 && landscore_landed(&g_score, &g_world, &order.stack)) {
        require(landworld_move_main(&g_world, &order.stack, data[1]) == LANDWORLD_OK);
    }
    if (data[0] % 3u == 2 && order.stack.count > 0 && landscore_sent_back(&g_score, &g_world, order.stack.changes[0])) {
        (void)landworld_send_back(&g_world, order.stack.changes[0]);
    }
}

static void check_end(void) {
    uint32_t arrived = 0;
    landscore_end(&g_score, &g_world);
    for (uint32_t change = 0; change < g_plan.config.changes + g_plan.added; change++) {
        if (!g_plan.changes[change].outside && g_plan.changes[change].arrives_s <= g_world.now_s) arrived++;
    }
    require(g_score.landed + g_score.sent_back + g_score.taken_back + g_score.left_over == arrived);
    require(g_score.wait_count == g_score.landed + g_score.wrongly_sent_back);
    require(g_score.wait_median_s <= g_score.wait_90th_s && g_score.wait_90th_s <= g_score.wait_longest_s);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    landworld_config config;
    if (size < HEAD) return 0;
    config = config_of(data);
    memset(&g_score, 0, sizeof g_score);
    require(landworld_invent(&g_plan, &config) && landworld_start(&g_world, &g_plan));
    for (size_t offset = HEAD; offset + STEP <= size && offset < HEAD + STEP * MOST_STEPS; offset += STEP) step(data + offset);
    check_end();
    return 0;
}
