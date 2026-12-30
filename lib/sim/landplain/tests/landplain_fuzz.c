#include <stddef.h>
#include <stdlib.h>

#include "lib/sim/landplain/landplain.h"

enum { HEAD = 20, MINUTE_S = 60 };

static landworld_plan g_plan;
static landworld g_world;
static landscore g_score;
static landplain g_plain;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landworld_config config_of(const uint8_t *data) {
    landworld_config config = {.seed = data[0], .packages = 1u + data[1] % 20u, .uses_most = 2, .checks = 2u + data[2] % 64u,
                               .check_most_s = data[3], .changes = data[4] % 40u, .changes_an_hour = 60, .machines = 1u + data[5] % 4u};
    config.build_fixed_s = data[6];
    config.faults = (landworld_faults){.breaks_permille = data[7], .breaks_with_permille = data[8], .unsteadies_permille = data[9],
                                       .unsteady_checks_permille = data[10] * 3u, .unsteady_reds = 7, .unsteady_runs = 11,
                                       .taken_back_permille = data[11], .taken_back_within_s = 900, .main_breaks = data[12] % 3u,
                                       .main_breaks_at_s = data[13] * 8u, .main_mended_after_s = 600, .sick_one_in = data[14] % 4u};
    config.faults.main_mended_outside = data[12] >> 7 != 0;
    config.faults.repair_of_nothing = config.faults.main_breaks > 0 && (data[12] >> 6 & 1u) != 0;
    for (uint32_t machine = 0; machine < 4; machine++) config.faults.machines[machine] = (landworld_health)(data[15] >> 2u * machine & 3u);
    return config;
}

static void check_end(uint32_t ends_s) {
    uint32_t arrived = 0;
    for (uint32_t change = 0; change < g_plan.config.changes + g_plan.added; change++) {
        if (!g_plan.changes[change].outside && g_plan.changes[change].arrives_s <= ends_s) arrived++;
    }
    require(g_world.now_s == ends_s);
    require(g_score.landed + g_score.sent_back + g_score.taken_back + g_score.left_over == arrived);
    require(g_score.wait_count == g_score.landed + g_score.wrongly_sent_back);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    landworld_config config;
    static landplain_rule rule;
    if (size < HEAD) return 0;
    config = config_of(data);
    rule = (landplain_rule){.batch_most = data[16] % 10u, .machine_slots = data[17], .ends_s = data[18] * MINUTE_S};
    rule.repeats_elsewhere = data[19] % 2u != 0;
    rule.judge = (landplain_judge)(data[19] / 2u % 4u);
    require(landworld_invent(&g_plan, &config) && landworld_start(&g_world, &g_plan));
    if (landplain_run(&g_plain, &g_world, &rule, &g_score)) check_end(rule.ends_s);
    else require(rule.batch_most == 0 || rule.batch_most > LANDPLAIN_BATCH || rule.machine_slots == 0 || rule.judge > LANDPLAIN_RETURNS_ALL);
    return 0;
}
