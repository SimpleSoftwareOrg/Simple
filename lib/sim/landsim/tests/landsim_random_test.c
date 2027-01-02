#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { WORLDS = 100, CHANGES = 60, HOUR_S = 3600, JOBS = LANDWORLD_MACHINES };

static landsim_state g_again;
static uint64_t g_running[JOBS];

static landworld_config config_of(uint64_t seed) {
    landworld_config config = {.seed = seed, .packages = 16, .uses_most = 1, .checks = 64, .check_least_s = 5, .check_most_s = 60,
                               .changes = CHANGES, .changes_an_hour = 12, .machines = 1u + (uint32_t)(seed % 5u), .build_fixed_s = 30};
    config.faults = (landworld_faults){.breaks_permille = 150, .breaks_with_permille = 60, .unsteadies_permille = 20,
                                       .unsteady_checks_permille = 30, .unsteady_reds = 3, .unsteady_runs = 19,
                                       .taken_back_permille = 60, .taken_back_within_s = HOUR_S, .main_breaks = seed % 3u,
                                       .main_breaks_at_s = 2 * HOUR_S, .main_mended_after_s = HOUR_S};
    config.faults.main_mended_outside = seed % 2u == 0;
    config.faults.repair_of_nothing = seed % 3u == 2;
    if (seed % 7u == 0) config.faults.unsteady_reds = 7;
    if (seed % 7u == 0) config.faults.unsteady_runs = 11;
    return config;
}

static bool run_world(uint64_t seed) {
    const landworld_config config = config_of(seed);
    kit_small(1);
    kit_setup.machine_slots = 2;
    kit_setup.ends_s = 60 * HOUR_S;
    return landworld_invent(&kit_plan, &config) && landsim_kit_run();
}

static bool is_landed(uint32_t change) {
    uint32_t times = 0;
    for (uint32_t place = 0; place < kit_world.main_count; place++) times += kit_world.main[place] == change ? 1u : 0;
    return times == 1;
}

static void check_fates(ctest_t *test) {
    const uint32_t rows = kit_plan.config.changes + kit_plan.added;
    uint32_t ours = 0;
    for (uint32_t change = 0; change < rows; change++) {
        const landscore_fate fate = kit_score.fates[change];
        if (kit_plan.changes[change].outside) continue;
        ours++;
        CHECK(test, is_landed(change) == (fate == LANDSCORE_LANDED));
        CHECK(test, kit_world.sent_back[change] == (fate == LANDSCORE_SENT_BACK || fate == LANDSCORE_WRONGLY_SENT_BACK));
    }
    CHECK_EQ_U64(test, kit_score.landed + kit_score.sent_back + kit_score.taken_back, ours);
    CHECK_EQ_U64(test, kit_score.left_over, 0);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
    CHECK_EQ_U64(test, kit_sim.state.line.count, 0);
}

static void check_tree_runs_once(ctest_t *test, const landline_fact *fact) {
    if (fact->kind == LANDLINE_BUILD_ENDED) g_running[fact->machine] = 0;
    if (fact->kind != LANDLINE_BUILD_STARTED) return;
    CHECK_EQ_U64(test, g_running[fact->machine], 0);
    for (uint32_t machine = 0; machine < JOBS; machine++) CHECK(test, g_running[machine] != fact->digest);
    g_running[fact->machine] = fact->digest;
}

static bool is_open_run(uint32_t machine, const landbook_key *key) {
    const landbook_run *run = &g_again.runs[machine];
    if (!g_again.is_busy[machine] || run->number == 0 || run->number != g_again.last_jobs[machine]) return false;
    return run->key.tree == key->tree && run->key.check == key->check;
}

static void check_run_is_new(ctest_t *test, const landbook_run *run) {
    CHECK(test, !g_again.is_busy[run->machine]);
    CHECK_EQ_U64(test, run->number, g_again.newest + 1u);
    for (uint32_t machine = 0; machine < JOBS; machine++) CHECK(test, !is_open_run(machine, &run->key));
}

static uint32_t next_fact(uint32_t from, landline_kind kind, uint32_t build) {
    uint32_t index = landsim_kit_next(kind, from);
    while (index < kit_sim.records && kit_log[index].fact.build != build) index = landsim_kit_next(kind, index + 1u);
    return index;
}

static uint32_t build_with(uint64_t digest, uint32_t before) {
    uint32_t build = 0;
    for (uint32_t index = landsim_kit_next(LANDLINE_BUILD_STARTED, 0); index < before; index = landsim_kit_next(LANDLINE_BUILD_STARTED, index + 1u)) {
        if (kit_log[index].fact.digest == digest) build = kit_log[index].fact.build;
    }
    return build;
}

static void check_landing(ctest_t *test, uint32_t landing) {
    const uint32_t build = build_with(kit_log[landing].fact.digest, landing);
    const uint32_t end = next_fact(0, LANDLINE_BUILD_ENDED, build);
    const landline_fact *ended = &kit_log[end].fact;
    uint32_t cleared = 0;
    CHECK(test, build != 0 && end < landing);
    CHECK_EQ_U64(test, ended->how, LANDLINE_DONE);
    CHECK_EQ_U64(test, ended->required, kit_plan.config.checks);
    CHECK_EQ_U64(test, ended->seen, ended->required);
    for (uint32_t index = next_fact(end, LANDLINE_RED_CLEARED, build); index < landing; index = next_fact(index + 1u, LANDLINE_RED_CLEARED, build)) cleared++;
    CHECK_EQ_U64(test, cleared, ended->reds);
}

static void check_log(ctest_t *test) {
    g_again = (landsim_state){.newest = 0};
    for (uint32_t machine = 0; machine < JOBS; machine++) g_running[machine] = 0;
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        const landsim_record *record = &kit_log[index];
        if (record->kind == LANDSIM_RUN_ASKED) check_run_is_new(test, &record->run);
        CHECK(test, landsim_fold(&g_again, record));
        CHECK(test, index == 0 || record->time_s >= kit_log[index - 1u].time_s);
        if (record->kind != LANDSIM_FACT) continue;
        check_tree_runs_once(test, &record->fact);
        if (record->fact.kind == LANDLINE_LANDING) check_landing(test, index);
    }
    ctest_raw(&g_again, sizeof g_again);
    ctest_raw(&kit_sim.state, sizeof kit_sim.state);
    CHECK_EQ_MEM(test, &g_again, sizeof g_again, &kit_sim.state, sizeof kit_sim.state);
}

static void t_every_change_ends_once_and_no_tree_runs_twice(ctest_t *test) {
    uint32_t held = 0;
    uint32_t marked = 0;
    for (uint64_t seed = 1; seed <= WORLDS; seed++) {
        CHECK(test, run_world(seed));
        check_fates(test);
        check_log(test);
        held += landsim_kit_count(LANDLINE_HELD);
        marked += landsim_kit_count(LANDLINE_MAIN_RED);
    }
    CHECK(test, held > 0 && marked > 0);
}

static void t_steady_faults_blame_nobody_wrongly(ctest_t *test) {
    for (uint64_t seed = 1; seed <= WORLDS; seed++) {
        landworld_config config = config_of(seed);
        config.faults.unsteadies_permille = config.faults.unsteady_checks_permille = 0;
        kit_small(1);
        kit_setup.ends_s = 60 * HOUR_S;
        CHECK(test, landworld_invent(&kit_plan, &config) && landsim_kit_run());
        check_fates(test);
        CHECK_EQ_U64(test, kit_score.wrongly_sent_back, 0);
        CHECK(test, kit_score.sent_back > 0);
    }
}

static uint64_t mix(uint64_t sum, uint64_t value) {
    return (sum ^ value) * 0x100000001B3u;
}

static uint64_t sum_of_log(void) {
    uint64_t sum = kit_sim.records;
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        const landsim_record *record = &kit_log[index];
        const landline_fact *fact = &record->fact;
        sum = mix(mix(mix(sum, record->kind), record->time_s), record->run_is_void);
        sum = mix(mix(mix(mix(sum, record->run.key.tree), record->run.key.check), record->run.number), record->run.machine);
        sum = mix(mix(mix(mix(sum, record->run.said), fact->kind), fact->digest), fact->seat);
        sum = mix(mix(mix(mix(sum, fact->change), fact->other_seat), fact->check), fact->build);
        sum = mix(mix(mix(mix(sum, fact->machine), fact->how), fact->reds), fact->time_s);
    }
    return sum;
}

static void t_the_same_seed_gives_the_same_log(ctest_t *test) {
    uint64_t sum;
    CHECK(test, run_world(14));
    sum = sum_of_log();
    CHECK(test, run_world(15));
    CHECK(test, sum_of_log() != sum);
    CHECK(test, run_world(14));
    CHECK_EQ_U64(test, sum_of_log(), sum);
}

CTEST_SUITE("landsim_random",
            {"every_change_ends_once_and_no_tree_runs_twice", t_every_change_ends_once_and_no_tree_runs_twice},
            {"steady_faults_blame_nobody_wrongly", t_steady_faults_blame_nobody_wrongly},
            {"the_same_seed_gives_the_same_log", t_the_same_seed_gives_the_same_log})
