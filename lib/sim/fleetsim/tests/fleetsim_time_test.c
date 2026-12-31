#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { SEED = 904, WORK_MS = 20000, START_MS = 3333, STALL_MS = 9000, EQUAL_BOXES = 7, WISH_MILLI = 1000, EQUAL_WORK_MS = 60000,
       EXACT_MS = 87500, NEAR_MS = 2, DELAY_MS = 10, ROOMY = 1000000 };

static const netsim_path WAY = {0, 1};

typedef struct ends {
    uint64_t at_ms[EQUAL_BOXES];
    const boxsim *boxes;
} ends;

static bool begins(void *context, uint64_t name) {
    const ends *seen = context;
    return name < EQUAL_BOXES && seen->at_ms[name] == 0;
}

static void finishes(void *context, uint64_t name, const boxsim_end *end) {
    ends *seen = context;
    if (end->cause == BOXSIM_EXIT) seen->at_ms[name] = seen->boxes->now_ms;
}

static uint64_t run_ms_of(const fleetkit_try *row) {
    return row->ended_ms - row->begun_ms;
}

static bool one_job(uint64_t stall_ms) {
    fleetsim *fleet = &fleetkit_world.fleet;
    bool good = fleetkit_open(SEED, 2) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(8);
    if (stall_ms != 0) machinesim_stall(&fleet->machines[1], fleet->world_ms + stall_ms);
    return good && fleetkit_run(60) && fleetkit_each_job_ended_once();
}

static void t_a_box_starts_at_the_time_of_its_order(ctest_t *test) {
    CHECK(test, one_job(0));
    CHECK(test, fleetkit_world.tries[0].begun_ms - fleetkit_world.tries[0].ordered_ms <= START_MS);
    CHECK(test, fleetkit_world.tries[0].begun_ms - fleetkit_world.tries[0].ordered_ms >= START_MS - 1);
}

static void t_a_stalled_machine_gives_its_boxes_no_time(ctest_t *test) {
    uint64_t whole_ms;
    CHECK(test, one_job(0));
    whole_ms = run_ms_of(&fleetkit_world.tries[0]);
    CHECK(test, one_job(STALL_MS));
    CHECK_EQ_U64(test, run_ms_of(&fleetkit_world.tries[0]), whole_ms + STALL_MS);
}

static const boxsim_hooks_ops time_box_ops = {.started = begins, .ended = finishes};

static void t_seven_boxes_that_do_not_divide_evenly_end_in_time(ctest_t *test) {
    static boxsim boxes;
    const boxsim_limits limits = {.memory_bytes = ROOMY, .disk_bytes = ROOMY};
    boxsim_script script = {.step_count = 1};
    ends seen = {.boxes = &boxes};
    script.steps[0].work[BOXSIM_CPU] = EQUAL_WORK_MS;
    script.steps[0].most[BOXSIM_CPU] = WISH_MILLI;
    CHECK(test, boxsim_init(&boxes, &machinesim_profiles[0], &(boxsim_hooks){&seen, &time_box_ops}, 0));
    for (uint64_t name = 0; name < EQUAL_BOXES; name++) CHECK_EQ_I64(test, boxsim_start(&boxes, name, &limits, &script), BOXSIM_OK);
    boxsim_advance(&boxes, EXACT_MS + NEAR_MS);
    for (uint64_t name = 0; name < EQUAL_BOXES; name++) CHECK(test, seen.at_ms[name] >= EXACT_MS);
}

static bool arrives(uint64_t cut_at_ms, uint64_t taken_at_ms) {
    static netsim net;
    static netsim_frame frame;
    const netsim_link good = {.least_ms = DELAY_MS, .most_ms = DELAY_MS};
    const netsim_link cut = {.least_ms = DELAY_MS, .most_ms = DELAY_MS, .cut = true};
    simrng_t random;
    simrng_seed(&random, SEED);
    frame.path = WAY;
    frame.len = 1;
    return netsim_init(&net, 2, &random) && netsim_link_set(&net, WAY, &good, 0) && netsim_send(&net, &frame, 0) == NETSIM_OK &&
           netsim_link_set(&net, WAY, &cut, cut_at_ms) && netsim_take(&net, taken_at_ms, &frame);
}

static void t_a_frame_due_before_a_cut_arrives_during_it(ctest_t *test) {
    CHECK(test, arrives(DELAY_MS + 2, DELAY_MS + 5));
    CHECK(test, !arrives(DELAY_MS - 2, DELAY_MS + 5));
}

static void t_a_frame_due_at_the_change_of_a_link_follows_the_new_one(ctest_t *test) {
    CHECK(test, arrives(DELAY_MS + 1, DELAY_MS + 1));
    CHECK(test, !arrives(DELAY_MS, DELAY_MS));
}

CTEST_SUITE("fleetsim_time",
    {"a_box_starts_at_the_time_of_its_order", t_a_box_starts_at_the_time_of_its_order},
    {"a_stalled_machine_gives_its_boxes_no_time", t_a_stalled_machine_gives_its_boxes_no_time},
    {"seven_boxes_that_do_not_divide_evenly_end_in_time", t_seven_boxes_that_do_not_divide_evenly_end_in_time},
    {"a_frame_due_before_a_cut_arrives_during_it", t_a_frame_due_before_a_cut_arrives_during_it},
    {"a_frame_due_at_the_change_of_a_link_follows_the_new_one", t_a_frame_due_at_the_change_of_a_link_follows_the_new_one})
