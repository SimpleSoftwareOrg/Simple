#include <stddef.h>
#include <stdlib.h>

#include "lib/sim/landsim/landsim.h"

enum { HEAD = 20, RECORDS = 4096, MINUTE_S = 60 };

static landworld_plan g_plan;
static landworld g_world;
static landscore g_score;
static landsim g_sim;
static landsim_state g_again;
static landsim_record g_log[RECORDS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landworld_config config_of(const uint8_t *data) {
    landworld_config config = {.seed = data[0], .packages = 1u + data[1] % 20u, .uses_most = 2, .checks = 2u + data[2] % 64u,
                               .check_most_s = data[3], .changes = data[4] % 100u, .changes_an_hour = 60, .machines = 1u + data[5] % 4u};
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

static void check_end(void) {
    g_again = (landsim_state){.newest = 0};
    for (uint32_t index = 0; index < g_sim.records; index++) require(landsim_fold(&g_again, &g_log[index]));
    require(g_again.newest == g_sim.state.newest && g_again.line.main_digest == g_sim.state.line.main_digest);
    require(g_again.line.count == g_sim.state.line.count);
    require(g_score.wrong_landings == 0);
    require(g_score.wait_count == g_score.landed + g_score.wrongly_sent_back);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    landworld_config config;
    landsim_setup setup = {.blame = landblame_next, .next_build = landrule_next_build, .may_land = landrule_may_land, .log = g_log};
    if (size < HEAD) return 0;
    config = config_of(data);
    setup.capacity = data[16] * 16u;
    setup.machine_slots = 1u + data[17];
    setup.ends_s = data[18] * 10u * MINUTE_S;
    require(landworld_invent(&g_plan, &config) && landworld_start(&g_world, &g_plan));
    if (landsim_run(&g_sim, &g_world, &setup, &g_score)) require(g_world.now_s == setup.ends_s);
    else require(g_sim.records == setup.capacity);
    check_end();
    return 0;
}
