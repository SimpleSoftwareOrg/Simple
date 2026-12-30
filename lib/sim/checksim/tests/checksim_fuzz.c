#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/sim/checksim/checksim.h"

enum {
    LAST_DAY_BEFORE = CHECKSIM_SWITCH_DAY - 1,
    LAST_DAY = CHECKSIM_SWITCH_DAY + 1,
    SHARE_MOST = 1000,
    RUNS_MOST = 400,
    CHANCE_MOST = 100000,
    WAIT_MOST = 5000,
    MOVES_MOST = 40,
    FAULTS_MOST = 100000,
    WEEK = 7
};

typedef struct fuzz_input {
    uint64_t seed;
    uint64_t draws;
    uint32_t share;
    uint32_t runs;
    uint32_t chance;
    uint32_t wait_ms;
    uint32_t moves;
    uint32_t faults;
} fuzz_input;

static checksim g_before;
static checksim g_sim;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void play_the_days_before(void) {
    const checksim_plan plan = {.seed = 1, .draws = 1, .limits = checkrule_usual()};
    if (g_before.day == LAST_DAY_BEFORE) return;
    checksim_init(&g_before, &plan);
    while (g_before.day < LAST_DAY_BEFORE) checksim_day(&g_before);
    require(g_before.report.to_drawn == 0 && g_before.report.late == 0);
}

static checkrule_limits limits_of(const fuzz_input *input) {
    checkrule_limits limits = checkrule_usual();
    limits.start_share = 1 + input->share % SHARE_MOST;
    limits.drawn_runs = 1 + input->runs % RUNS_MOST;
    limits.looks[0] = limits.drawn_runs;
    limits.drawn_chance = input->chance % CHANCE_MOST;
    limits.drawn_wait_ms = input->wait_ms % WAIT_MOST;
    limits.week_moves = input->moves % MOVES_MOST;
    return limits;
}

static void begin(const fuzz_input *input) {
    memcpy(&g_sim, &g_before, sizeof g_sim);
    g_sim.plan.limits = limits_of(input);
    simrng_seed(&g_sim.world, input->seed);
    simrng_seed(&g_sim.draws, input->draws);
    for (uint32_t corner = 0; corner < CHECKSIM_CORNERS; corner++) {
        g_sim.kinds[corner][0].chance += input->faults % FAULTS_MOST;
        g_sim.kinds[corner][1].chance += input->faults % FAULTS_MOST;
    }
}

static void check_moves(void) {
    uint32_t recent = 0;
    for (uint32_t index = 0; index < g_sim.report.to_drawn; index++) recent += g_sim.moves[index] + WEEK > g_sim.day ? 1u : 0u;
    require(recent <= g_sim.plan.limits.week_moves);
}

static void check_checks(void) {
    uint64_t back = 0;
    for (uint32_t index = 0; index < CHECKSIM_CHECKS; index++) {
        const checksim_check *check = &g_sim.checks[index];
        require(check->group == CHECKRULE_NO_GROUP || check->times_drawn == 0);
        require(check->share == (check->state == CHECKRULE_DRAWN ? g_sim.plan.limits.start_share : CHECKRULE_EVERY_EDIT));
        back += check->times_back;
    }
    require(back == g_sim.report.back);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {0};
    if (size != 0) memcpy(&input, data, size < sizeof input ? size : sizeof input);
    play_the_days_before();
    begin(&input);
    while (g_sim.day < LAST_DAY) {
        const checksim_report *report = &g_sim.report;
        checksim_day(&g_sim);
        require(report->passed_unseen == 0 && report->on_edit + report->late + report->in_production == report->made);
        check_moves();
    }
    check_checks();
    return 0;
}
