#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetsweep.h"

enum { HOSTS = 3, WALL_MS = 600000, ROWS = 8, SEED = 906, HOUR_MS = 3600000, LAST_ASK_MS = 1985000 };

typedef struct fixed_run {
    uint32_t start_ms;
    uint32_t work_ms;
    uint8_t work_class;
    fleetsweep_plant plant;
    fleetsweep_check check;
    uint32_t dropped;
    uint32_t fault_count;
    fleetsim_fault faults[ROWS];
} fixed_run;

static const fixed_run slow_start_and_a_second_try = {
    .start_ms = 120000, .work_ms = 5000, .work_class = NODEWORK_PURE, .plant = FLEETSWEEP_EARLY_GONE, .check = FLEETSWEEP_ONE_START,
    .fault_count = 3,
    .faults = {{.at_ms = 10000, .lasts_ms = 75000, .kind = FLEETSIM_LINK_CUT, .host = 0, .other = 1},
               {.at_ms = 10000, .lasts_ms = 75000, .kind = FLEETSIM_LINK_CUT, .host = 1, .other = 0},
               {.at_ms = 60000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1}}};

static const fixed_run exclusive_and_a_lost_placement = {
    .start_ms = 100, .work_ms = 60000, .work_class = NODEWORK_EXCLUSIVE, .plant = FLEETSWEEP_LOG_CUT, .check = FLEETSWEEP_ONE_LIFE,
    .fault_count = 4,
    .faults = {{.at_ms = 0, .lasts_ms = 5000, .kind = FLEETSIM_PROCESS_KILL, .host = 2},
               {.at_ms = 2050, .lasts_ms = 2000, .kind = FLEETSIM_LINK_DELAY, .host = 0, .other = 1, .amount = 10000},
               {.at_ms = 3300, .lasts_ms = 90000, .kind = FLEETSIM_LINK_CUT, .host = 1, .other = 0},
               {.at_ms = 3500, .lasts_ms = 1000, .kind = FLEETSIM_PROCESS_KILL, .host = 0}}};

static const fixed_run eight_crashes = {
    .start_ms = 100, .work_ms = 60000, .work_class = NODEWORK_EXCLUSIVE, .plant = FLEETSWEEP_NO_PLANT, .dropped = 1,
    .fault_count = 8,
    .faults = {{.at_ms = 10000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
               {.at_ms = 20000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
               {.at_ms = 30000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
               {.at_ms = 40000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
               {.at_ms = 50000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
               {.at_ms = 60000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
               {.at_ms = 70000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
               {.at_ms = 80000, .lasts_ms = 1000, .kind = FLEETSIM_MACHINE_CRASH, .host = 1}}};

static const fleetsweep_plan *plan_of(const fixed_run *run) {
    static fleetsweep_plan plan;
    fleetsweep_job *job = &plan.jobs[0];
    memset(&plan, 0, sizeof plan);
    plan.seed = SEED;
    plan.hosts = HOSTS;
    plan.job_count = 1;
    plan.fault_count = run->fault_count;
    for (uint32_t host = 0; host < HOSTS; host++) plan.profiles[host] = machinesim_profiles[0];
    memcpy(plan.faults, run->faults, sizeof run->faults);
    job->demand = (nodework_demand){.memory_bytes = 1000000000, .cpu_milli = 1000};
    job->wall_limit_ms = WALL_MS;
    job->work_class = run->work_class;
    job->script = (boxsim_script){.step_count = 1, .start_ms = run->start_ms, .code = 1, .digest = SEED};
    job->script.steps[0].work[BOXSIM_CPU] = run->work_ms;
    job->script.steps[0].most[BOXSIM_CPU] = 1000;
    return &plan;
}

static void check_fixed(ctest_t *test, const fixed_run *run) {
    static fleetsweep_result result;
    fleetsweep_run(plan_of(run), FLEETSWEEP_NO_PLANT, &result);
    CHECK_EQ_U64(test, result.broken, 0);
    CHECK_EQ_U64(test, result.dropped, run->dropped);
    if (run->plant == FLEETSWEEP_NO_PLANT) return;
    fleetsweep_run(plan_of(run), run->plant, &result);
    CHECK(test, fleetsweep_found(&result, run->check));
}

static void t_a_slow_start_behind_a_cut_while_a_second_try_wins(ctest_t *test) {
    check_fixed(test, &slow_start_and_a_second_try);
}

static void t_exclusive_work_whose_placement_the_head_forgot(ctest_t *test) {
    check_fixed(test, &exclusive_and_a_lost_placement);
}

static void t_a_job_is_dropped_after_eight_crashes_and_that_is_no_find(ctest_t *test) {
    check_fixed(test, &eight_crashes);
}

static void t_a_run_whose_job_is_never_asked_is_red(ctest_t *test) {
    static fleetsweep_result result;
    static fleetsweep_plan plan;
    plan = *plan_of(&eight_crashes);
    plan.fault_count = 1;
    plan.faults[0] = (fleetsim_fault){.at_ms = 1, .lasts_ms = HOUR_MS, .kind = FLEETSIM_PROCESS_KILL};
    plan.jobs[0].at_ms = 1000;
    fleetsweep_run(&plan, FLEETSWEEP_NO_PLANT, &result);
    CHECK_EQ_U64(test, result.broken, 1u << FLEETSWEEP_RUNS);
}

static void run_with_the_head_down(uint32_t job_count, fleetsweep_result *result) {
    static fleetsweep_plan plan;
    plan = *plan_of(&eight_crashes);
    plan.fault_count = 1;
    plan.faults[0] = (fleetsim_fault){.at_ms = 1, .lasts_ms = LAST_ASK_MS, .kind = FLEETSIM_PROCESS_KILL};
    plan.jobs[0].at_ms = 1000;
    plan.jobs[1] = plan.jobs[0];
    plan.job_count = job_count;
    fleetsweep_run(&plan, FLEETSWEEP_NO_PLANT, result);
}

static void t_the_last_of_the_asks_is_good_and_one_more_is_red(ctest_t *test) {
    static fleetsweep_result result;
    run_with_the_head_down(1, &result);
    CHECK_EQ_U64(test, result.broken, 0);
    run_with_the_head_down(2, &result);
    CHECK(test, fleetsweep_found(&result, FLEETSWEEP_RUNS));
}

static void t_a_red_run_says_its_seed_and_its_fault_rows(ctest_t *test) {
    static char text[FLEETSWEEP_TEXT_BYTES];
    static fleetsweep_result result;
    const fleetsweep_plan *plan = plan_of(&slow_start_and_a_second_try);
    fleetsweep_run(plan, FLEETSWEEP_EARLY_GONE, &result);
    CHECK(test, fleetsweep_say(text, plan, &result) == strlen(text));
    CHECK(test, strstr(text, "seed 906: check 1 broken at ") == text);
    CHECK(test, strstr(text, "{.at_ms = 10000, .lasts_ms = 75000, .kind = 1, .host = 0, .other = 1, .amount = 0},\n") != NULL);
    CHECK(test, strstr(text, "{.at_ms = 10000, .lasts_ms = 75000, .kind = 1, .host = 1, .other = 0, .amount = 0},\n") != NULL);
}

CTEST_SUITE("fleetsweep_fixed",
    {"a_slow_start_behind_a_cut_while_a_second_try_wins", t_a_slow_start_behind_a_cut_while_a_second_try_wins},
    {"exclusive_work_whose_placement_the_head_forgot", t_exclusive_work_whose_placement_the_head_forgot},
    {"a_job_is_dropped_after_eight_crashes_and_that_is_no_find", t_a_job_is_dropped_after_eight_crashes_and_that_is_no_find},
    {"a_run_whose_job_is_never_asked_is_red", t_a_run_whose_job_is_never_asked_is_red},
    {"the_last_of_the_asks_is_good_and_one_more_is_red", t_the_last_of_the_asks_is_good_and_one_more_is_red},
    {"a_red_run_says_its_seed_and_its_fault_rows", t_a_red_run_says_its_seed_and_its_fault_rows})
