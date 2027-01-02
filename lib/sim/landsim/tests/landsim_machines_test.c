#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { HOUR_S = 3600, FEW = 60, MANY = 220, CHECKS = 64, SEEDS = 3, WORLDS = 60, WAIT_S = 5400, RECORDS = 1000 };

typedef struct seen {
    uint64_t out_s[LANDWORLD_MACHINES];
    uint32_t jobs[LANDWORLD_MACHINES];
    uint32_t most_out;
} seen;

static landsim_state g_again;
static seen g_seen;
static uint32_t g_repeats;

static bool invent(uint64_t seed, uint32_t changes, uint32_t machines, landworld_faults faults) {
    const landworld_config config = {.seed = seed, .packages = 16, .uses_most = 1, .checks = CHECKS, .check_least_s = 5, .check_most_s = 60,
                                     .changes = changes, .changes_an_hour = changes / 10u, .machines = machines, .build_fixed_s = 30, .faults = faults};
    kit_small(1);
    kit_setup.machine_slots = 2;
    kit_setup.ends_s = 60 * HOUR_S;
    return landworld_invent(&kit_plan, &config);
}

static uint32_t tried_before(uint32_t start) {
    uint32_t machines = 0;
    for (uint32_t index = landsim_kit_next(LANDLINE_BUILD_STARTED, 0); index < start; index = landsim_kit_next(LANDLINE_BUILD_STARTED, index + 1u)) {
        if (kit_log[index].fact.digest == kit_log[start].fact.digest) machines |= UINT32_C(1) << kit_log[index].fact.machine;
    }
    return machines;
}

static bool can_start(uint32_t machine, uint32_t now_s) {
    if (g_again.is_busy[machine] || landsim_is_out(&g_again, kit_plan.config.machines, machine)) return false;
    return g_again.machines[machine].rests_until_s <= now_s;
}

static void check_job(ctest_t *test, uint32_t index, uint32_t machine) {
    const uint32_t tried = kit_log[index].kind == LANDSIM_FACT ? tried_before(index) : 0;
    g_seen.jobs[machine]++;
    CHECK(test, can_start(machine, kit_log[index].time_s));
    if (tried != 0) g_repeats++;
    if ((tried >> machine & 1u) == 0) return;
    for (uint32_t other = 0; other < kit_plan.config.machines; other++) {
        CHECK(test, (tried >> other & 1u) != 0 || !can_start(other, kit_log[index].time_s));
    }
}

static void check_jobs(ctest_t *test) {
    g_again = (landsim_state){.newest = 0};
    g_seen = (seen){.most_out = 0};
    for (uint32_t index = 0; index < kit_sim.records; index++) {
        const landsim_record *record = &kit_log[index];
        uint32_t out = 0;
        for (uint32_t machine = 0; machine < kit_plan.config.machines; machine++) {
            if (!landsim_is_out(&g_again, kit_plan.config.machines, machine)) continue;
            g_seen.out_s[machine] += record->time_s - kit_log[index - 1u].time_s;
            out++;
        }
        if (out > g_seen.most_out) g_seen.most_out = out;
        if (record->kind == LANDSIM_RUN_ASKED) check_job(test, index, record->run.machine);
        if (record->kind == LANDSIM_FACT && record->fact.kind == LANDLINE_BUILD_STARTED) check_job(test, index, record->fact.machine);
        CHECK(test, landsim_fold(&g_again, record));
    }
    ctest_raw(&g_again, sizeof g_again);
    ctest_raw(&kit_sim.state, sizeof kit_sim.state);
    CHECK_EQ_MEM(test, &g_again, sizeof g_again, &kit_sim.state, sizeof kit_sim.state);
}

static void check_nobody_is_blamed_wrongly(ctest_t *test) {
    CHECK(test, landsim_kit_run());
    CHECK(test, kit_score.sent_back > 0);
    CHECK_EQ_U64(test, kit_score.wrongly_sent_back, 0);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
    CHECK_EQ_U64(test, kit_score.left_over, 0);
    check_jobs(test);
}

static void t_the_sick_machine_is_shut_out(ctest_t *test) {
    const landworld_faults faults = {.breaks_permille = 100, .sick_one_in = 8, .machines = {LANDWORLD_SICK}};
    for (uint32_t world = 0; world < 3 * SEEDS; world++) {
        CHECK(test, invent(1u + world / 3u, FEW, 2u + world % 3u, faults));
        check_nobody_is_blamed_wrongly(test);
        CHECK(test, landsim_is_out(&kit_sim.state, kit_plan.config.machines, 0));
        CHECK_EQ_U64(test, g_seen.most_out, 1);
        CHECK(test, g_seen.jobs[0] * 2u < g_seen.jobs[1]);
        for (uint32_t machine = 1; machine < kit_plan.config.machines; machine++) CHECK_EQ_U64(test, g_seen.out_s[machine], 0);
    }
}

static void t_three_flaky_checks_shut_out_no_machine_for_long(ctest_t *test) {
    const landworld_faults faults = {.unsteady_reds = 3, .unsteady_runs = 19};
    CHECK(test, invent(4, MANY, 4, faults));
    kit_plan.checks[5].unsteady = kit_plan.checks[20].unsteady = kit_plan.checks[40].unsteady = true;
    CHECK(test, landsim_kit_run());
    CHECK(test, kit_score.landed > 200);
    check_jobs(test);
    for (uint32_t machine = 0; machine < kit_plan.config.machines; machine++) {
        CHECK(test, 100u * g_seen.out_s[machine] < kit_log[kit_sim.records - 1u].time_s);
    }
}

static uint32_t say(uint32_t number, uint32_t machine, uint32_t tree, landbook_said said) {
    const landbook_run run = {.key = {tree, tree % LANDWORLD_CHECKS}, .number = number, .machine = machine};
    landsim_record record = {.kind = LANDSIM_RUN_ASKED, .run = run};
    bool holds = landsim_fold(&g_again, &record);
    record.kind = LANDSIM_RUN_ANSWERED;
    record.run.said = said;
    holds = holds && landsim_fold(&g_again, &record);
    return holds ? number + 1u : 0;
}

static uint32_t doubt(uint32_t number, uint32_t machine, uint32_t doubts) {
    for (uint32_t index = 0; index < doubts; index++) {
        const uint32_t tree = 1u + machine * LANDWORLD_MACHINES * 2u + index;
        number = say(number, machine, tree, LANDBOOK_RED);
        number = say(number, (machine + 1u) % LANDWORLD_MACHINES, tree, LANDBOOK_GREEN);
    }
    return number;
}

static uint32_t count_out(uint32_t machines) {
    uint32_t out = 0;
    for (uint32_t machine = 0; machine < machines; machine++) out += landsim_is_out(&g_again, machines, machine);
    return out;
}

static void t_never_more_than_half_are_out(ctest_t *test) {
    const uint32_t counts[] = {1, 2, 3, LANDWORLD_MACHINES};
    for (uint32_t index = 0; index < 4; index++) {
        const uint32_t machines = counts[index];
        uint32_t number = 1;
        g_again = (landsim_state){.newest = 0};
        for (uint32_t machine = 0; machine < machines; machine++) number = doubt(number, machine, LANDSIM_DOUBTS + machine);
        CHECK(test, number > 1);
        CHECK_EQ_U64(test, count_out(machines), machines / 2u);
        for (uint32_t machine = 0; machine < machines; machine++) {
            CHECK(test, landsim_is_out(&g_again, machines, machine) == (machine >= machines - machines / 2u));
        }
        g_again = (landsim_state){.newest = 0};
        for (uint32_t machine = 0; machine < machines; machine++) doubt(1u + machine * 100u, machine, LANDSIM_DOUBTS);
        CHECK_EQ_U64(test, count_out(machines), machines / 2u);
    }
}

static void t_two_doubts_are_not_enough(ctest_t *test) {
    g_again = (landsim_state){.newest = 0};
    doubt(1, 0, LANDSIM_DOUBTS - 1);
    CHECK_EQ_U64(test, g_again.machines[0].doubts, LANDSIM_DOUBTS - 1);
    CHECK_EQ_U64(test, count_out(3), 0);
}

static void t_a_doubt_ends_with_its_row(ctest_t *test) {
    uint32_t number;
    g_again = (landsim_state){.newest = 0};
    number = doubt(1, 0, LANDSIM_DOUBTS);
    for (uint32_t tree = LANDWORLD_CHECKS; tree < 8 * LANDWORLD_CHECKS; tree++) {
        number = say(number, 1, tree, LANDBOOK_GREEN);
        CHECK_EQ_U64(test, g_again.machines[0].doubts, landbook_doubts(g_again.book, LANDSIM_ROWS, 0));
    }
    CHECK_EQ_U64(test, g_again.machines[0].doubts, 0);
}

static void check_the_line_goes_on(ctest_t *test, landworld_health health, uint32_t longest_s) {
    const landworld_faults faults = {.breaks_permille = 100, .machines = {health}};
    for (uint32_t world = 0; world < 3 * SEEDS; world++) {
        CHECK(test, invent(1u + world / 3u, FEW, 2u + world % 3u, faults));
        kit_setup.capacity = RECORDS;
        check_nobody_is_blamed_wrongly(test);
        CHECK(test, kit_score.wait_longest_s < longest_s);
    }
}

static void t_a_machine_that_always_fails_does_not_stop_the_line(ctest_t *test) {
    check_the_line_goes_on(test, LANDWORLD_FAILING, HOUR_S);
}

static void t_a_silent_machine_costs_time_and_no_blame(ctest_t *test) {
    check_the_line_goes_on(test, LANDWORLD_SILENT, WAIT_S);
}

static void t_a_build_with_too_many_reds_goes_to_another_machine(ctest_t *test) {
    const landworld_faults faults = {.unsteady_checks_permille = 700, .unsteady_reds = 7, .unsteady_runs = 11};
    g_repeats = 0;
    for (uint32_t seed = 1; seed <= WORLDS / 3; seed++) {
        CHECK(test, invent(seed, FEW, 4, faults));
        CHECK(test, landsim_kit_run());
        check_jobs(test);
    }
    CHECK(test, g_repeats > 0);
}

static void t_a_build_is_repeated_on_a_machine_that_has_not_tried_it(ctest_t *test) {
    g_repeats = 0;
    for (uint32_t seed = 1; seed <= WORLDS; seed++) {
        landworld_faults faults = {.breaks_permille = 100, .sick_one_in = 1u + seed % 9u, .machines = {LANDWORLD_SILENT, LANDWORLD_FAILING}};
        const uint32_t machines = 4u + seed % 5u;
        faults.machines[machines - 1u] = LANDWORLD_SICK;
        CHECK(test, invent(seed, FEW, machines, faults));
        check_nobody_is_blamed_wrongly(test);
    }
    CHECK(test, g_repeats > 0);
}

CTEST_SUITE("landsim_machines",
            {"the_sick_machine_is_shut_out", t_the_sick_machine_is_shut_out},
            {"three_flaky_checks_shut_out_no_machine_for_long", t_three_flaky_checks_shut_out_no_machine_for_long},
            {"never_more_than_half_are_out", t_never_more_than_half_are_out},
            {"two_doubts_are_not_enough", t_two_doubts_are_not_enough},
            {"a_doubt_ends_with_its_row", t_a_doubt_ends_with_its_row},
            {"a_machine_that_always_fails_does_not_stop_the_line", t_a_machine_that_always_fails_does_not_stop_the_line},
            {"a_silent_machine_costs_time_and_no_blame", t_a_silent_machine_costs_time_and_no_blame},
            {"a_build_with_too_many_reds_goes_to_another_machine", t_a_build_with_too_many_reds_goes_to_another_machine},
            {"a_build_is_repeated_on_a_machine_that_has_not_tried_it", t_a_build_is_repeated_on_a_machine_that_has_not_tried_it})
