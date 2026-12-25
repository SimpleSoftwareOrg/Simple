#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/placerule/placerule.h"
#include "lib/mod/nodework/nodeplace/tests/nodeplace_bench.h"
#include "lib/sim/simrng/simrng.h"

enum { NODE = 4, SIZE = 1000, SEED = 942, QUESTIONS = 1000, MACHINES = 24, SPEEDS = 4, SECOND_US = 1000000,
       WORKS = 5, IN_LINE = 4, SMALL_MS = 100000, LARGE_MS = 240000, HEAD_START_US = 300000000, LAST_OLDER_US = 94000000 };

static const uint64_t TIB = 1ull << 40u;
static const int64_t WAIT_WRAP_US = 4294967296000;

typedef struct race {
    uint32_t older_ms;
    uint32_t younger_ms;
    int64_t head_start_us;
    int64_t wait_us;
} race;

static bool open_least(void) {
    farm_use_rule(NODEPLACE_LEAST_LOADED);
    return farm_open();
}

static bool join_at(int64_t time_us) {
    nodework_demand size = farm_demand(SIZE);
    farm_set_time(time_us);
    return farm_join(NODE, &size);
}

static uint64_t only_placed(ctest_t *test) {
    farm_placed placed = {0};
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    CHECK(test, farm_placed_at(0, &placed));
    return placed.event.job;
}

static void check_first(ctest_t *test, const race *run, bool older_first) {
    nodework_demand demand = farm_demand(SIZE);
    int64_t second_us = FARM_START_US + run->head_start_us;
    uint64_t older;
    uint64_t younger;
    CHECK(test, open_least());
    older = farm_want_work(&demand, NODEWORK_PURE, run->older_ms);
    farm_set_time(second_us);
    younger = farm_want_work(&demand, NODEWORK_PURE, run->younger_ms);
    CHECK(test, join_at(second_us + run->wait_us));
    CHECK_EQ_U64(test, only_placed(test), older_first ? older : younger);
}

static void t_the_smaller_job_goes_first_and_the_older_one_catches_up(ctest_t *test) {
    race run = {.older_ms = LARGE_MS, .younger_ms = SMALL_MS};
    check_first(test, &run, false);
    run.head_start_us = HEAD_START_US;
    check_first(test, &run, true);
}

static void t_jobs_without_a_known_time_keep_their_order(ctest_t *test) {
    static const uint32_t works[IN_LINE] = {UINT32_MAX, LARGE_MS, UINT32_MAX, SMALL_MS};
    static const uint32_t expected[IN_LINE] = {3, 0, 2, 1};
    nodework_demand demand = farm_demand(1);
    uint64_t jobs[IN_LINE];
    CHECK(test, open_least());
    for (uint32_t index = 0; index < IN_LINE; index++) {
        farm_set_time(FARM_START_US + (int64_t)index * SECOND_US);
        jobs[index] = farm_want_work(&demand, NODEWORK_PURE, works[index]);
    }
    CHECK(test, join_at(FARM_START_US + (int64_t)IN_LINE * SECOND_US));
    CHECK_EQ_U64(test, farm_placed_count(), IN_LINE);
    for (uint32_t index = 0; index < IN_LINE; index++) {
        farm_placed placed = {0};
        CHECK(test, farm_placed_at(index, &placed));
        CHECK_EQ_U64(test, placed.event.job, jobs[expected[index]]);
    }
}

static void t_a_job_without_a_known_time_counts_as_120_seconds(ctest_t *test) {
    race run = {.older_ms = UINT32_MAX, .younger_ms = PLACERULE_GUESS_MS};
    check_first(test, &run, true);
    run.younger_ms = PLACERULE_GUESS_MS - 1;
    check_first(test, &run, false);
    run.head_start_us = HEAD_START_US;
    check_first(test, &run, true);
}

static void t_the_longest_known_time_is_no_guess(ctest_t *test) {
    race run = {.older_ms = UINT32_MAX - 1u, .younger_ms = LARGE_MS};
    check_first(test, &run, false);
}

static void t_the_wait_ends_at_the_time_of_the_event(ctest_t *test) {
    race run = {.older_ms = LARGE_MS, .younger_ms = SMALL_MS, .head_start_us = HEAD_START_US, .wait_us = LAST_OLDER_US};
    check_first(test, &run, true);
    run.wait_us += SECOND_US;
    check_first(test, &run, false);
}

static void t_a_wait_of_many_weeks_is_not_cut(ctest_t *test) {
    race run = {.older_ms = LARGE_MS, .younger_ms = SMALL_MS, .head_start_us = WAIT_WRAP_US};
    check_first(test, &run, true);
}

static nodeplace_node node_of(const nodework_demand *size) {
    return (nodeplace_node){.size = *size, .room = *size, .open = true};
}

static void t_an_empty_node_takes_a_job_with_too_many_threads(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    uint64_t job;
    demand.cpu_milli = 40 * SIZE;
    demand.disk_operations = 40 * SIZE;
    demand.network_bytes = 40ull * SIZE * FARM_KIB;
    CHECK(test, open_least());
    CHECK(test, join_at(FARM_START_US));
    job = farm_want_job(&demand, NODEWORK_PURE);
    CHECK_EQ_U64(test, only_placed(test), job);
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    demand = (nodework_demand){.memory_bytes = FARM_KIB};
    job = farm_want_job(&demand, NODEWORK_PURE);
    CHECK_EQ_U64(test, only_placed(test), job);
}

static void t_memory_and_disk_space_are_never_cut_to_the_machine(ctest_t *test) {
    nodework_demand size = farm_demand(SIZE);
    nodeplace_node node = node_of(&size);
    nodework_demand demand = size;
    CHECK(test, nodeplace_least_fits(&node, &demand));
    demand.memory_bytes++;
    CHECK(test, !nodeplace_least_fits(&node, &demand));
    demand = size;
    demand.disk_bytes++;
    CHECK(test, !nodeplace_least_fits(&node, &demand));
    node.room.disk_bytes--;
    CHECK(test, !nodeplace_least_fits(&node, &size));
}

static void t_a_disk_of_many_tib_is_never_overbooked(ctest_t *test) {
    nodework_demand size = farm_demand(SIZE);
    nodework_demand demand = farm_demand(1);
    nodeplace_node node;
    size.disk_bytes = 8 * TIB;
    node = node_of(&size);
    demand.disk_bytes = 9 * TIB;
    CHECK(test, !nodeplace_least_fits(&node, &demand));
    demand.disk_bytes = 3 * TIB;
    CHECK(test, nodeplace_least_fits(&node, &demand));
    node.room.disk_bytes = 3 * TIB;
    CHECK(test, nodeplace_least_fits(&node, &demand));
    node.room.disk_bytes = 2 * TIB;
    CHECK(test, !nodeplace_least_fits(&node, &demand));
}

static void check_no_size(ctest_t *test, const nodework_demand *size) {
    nodework_demand whole = farm_demand(SIZE);
    nodework_demand nothing = {0};
    nodeplace_node nodes[2] = {node_of(size), node_of(&whole)};
    nodeplace_question question = {.nodes = nodes, .node_count = 2, .demand = nothing};
    nodes[0].speed_milli = 8 * PLACERULE_SPEED_MILLI;
    CHECK_EQ_U64(test, nodeplace_least_loaded(&question).reason, NODEPLACE_CHOSEN);
    CHECK_EQ_U64(test, nodeplace_least_loaded(&question).node, 1);
    question.node_count = 1;
    CHECK_EQ_U64(test, nodeplace_least_loaded(&question).reason, NODEPLACE_NO_OPEN_NODE);
}

static void check_no_report(ctest_t *test, uint32_t rule) {
    nodework_demand nothing = {0};
    nodework_demand size = farm_demand(1);
    farm_use_rule(rule);
    CHECK(test, farm_open());
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_HEALTHY), EVTEST_OK);
    CHECK(test, farm_want_job(&nothing, NODEWORK_PURE) != 0);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    farm_set_size(NODE, &size);
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
}

static void t_a_machine_without_a_size_gets_no_job_also_a_fast_one(ctest_t *test) {
    nodework_demand size = {0};
    check_no_size(test, &size);
    size = farm_demand(SIZE);
    size.cpu_milli = 0;
    check_no_size(test, &size);
    size = farm_demand(SIZE);
    size.memory_bytes = 0;
    check_no_size(test, &size);
    check_no_report(test, NODEPLACE_FIRST_FIT);
    check_no_report(test, NODEPLACE_LEAST_LOADED);
}

static uint32_t drawn(simrng_t *random, uint32_t most) {
    return (uint32_t)simrng_below(random, (uint64_t)most + 1u);
}

static demand_claim drawn_claim(simrng_t *random, const demand_claim *most) {
    demand_claim claim = {0};
    claim.processor_milli = drawn(random, most->processor_milli);
    claim.memory_kib = drawn(random, most->memory_kib);
    claim.space_kib = drawn(random, most->space_kib);
    claim.disk_operations_per_s = drawn(random, most->disk_operations_per_s);
    claim.network_kib_per_s = drawn(random, most->network_kib_per_s);
    return claim;
}

static placerule_machine drawn_machine(simrng_t *random) {
    static const demand_claim most = {.processor_milli = 7, .memory_kib = 19, .space_kib = 19, .disk_operations_per_s = 15,
                                      .network_kib_per_s = 15};
    static const uint32_t speeds[SPEEDS] = {0, 500, 1000, 3000};
    placerule_machine machine = {.size = drawn_claim(random, &most)};
    machine.size.processor_milli++;
    machine.size.memory_kib++;
    machine.booked = drawn_claim(random, &machine.size);
    machine.speed_milli = speeds[drawn(random, SPEEDS - 1)];
    machine.open = drawn(random, 3) != 0;
    return machine;
}

static nodework_demand bytes_of(const demand_claim *claim) {
    return (nodework_demand){.memory_bytes = (uint64_t)claim->memory_kib * FARM_KIB,
                             .disk_bytes = (uint64_t)claim->space_kib * FARM_KIB,
                             .network_bytes = (uint64_t)claim->network_kib_per_s * FARM_KIB,
                             .cpu_milli = claim->processor_milli, .disk_operations = claim->disk_operations_per_s};
}

static nodeplace_node node_like(const placerule_machine *machine) {
    nodework_demand used = bytes_of(&machine->booked);
    nodeplace_node node = {.size = bytes_of(&machine->size), .speed_milli = machine->speed_milli, .open = machine->open};
    node.room = (nodework_demand){.memory_bytes = node.size.memory_bytes - used.memory_bytes,
                                  .disk_bytes = node.size.disk_bytes - used.disk_bytes,
                                  .network_bytes = node.size.network_bytes - used.network_bytes,
                                  .cpu_milli = node.size.cpu_milli - used.cpu_milli,
                                  .disk_operations = node.size.disk_operations - used.disk_operations};
    return node;
}

static uint8_t reason_like(placerule_reason reason) {
    if (reason == PLACERULE_FITS) return NODEPLACE_CHOSEN;
    return reason == PLACERULE_NOT_OPEN ? NODEPLACE_NO_OPEN_NODE : NODEPLACE_NO_ROOM;
}

static uint8_t check_same_answer(ctest_t *test, simrng_t *random) {
    static const demand_claim most = {.processor_milli = 9, .memory_kib = 7, .space_kib = 7, .disk_operations_per_s = 7,
                                      .network_kib_per_s = 7};
    static placerule_machine machines[MACHINES];
    static nodeplace_node nodes[MACHINES];
    placerule_question plain = {.machines = machines, .count = 1u + drawn(random, MACHINES - 1)};
    nodeplace_question question = {.nodes = nodes, .node_count = (uint16_t)plain.count};
    placerule_answer expected;
    nodeplace_answer answer;
    plain.job.claim = drawn_claim(random, &most);
    question.demand = bytes_of(&plain.job.claim);
    for (uint32_t index = 0; index < plain.count; index++) {
        machines[index] = drawn_machine(random);
        nodes[index] = node_like(&machines[index]);
        CHECK(test, nodeplace_least_fits(&nodes[index], &question.demand) ==
                        (placerule_fits(&machines[index], &plain.job) == PLACERULE_FITS));
    }
    expected = placerule_least_loaded(&plain);
    answer = nodeplace_least_loaded(&question);
    CHECK_EQ_U64(test, answer.reason, reason_like(expected.reason));
    if (answer.reason == NODEPLACE_CHOSEN) CHECK_EQ_U64(test, answer.node, expected.machine);
    return answer.reason;
}

static void t_the_same_question_gets_the_same_answer_as_placerule(ctest_t *test) {
    uint32_t seen[NODEPLACE_NO_ROOM + 1] = {0};
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < QUESTIONS; index++) seen[check_same_answer(test, &random)]++;
    CHECK(test, seen[NODEPLACE_CHOSEN] > QUESTIONS / 4);
    CHECK(test, seen[NODEPLACE_NO_ROOM] > 0);
    CHECK(test, seen[NODEPLACE_NO_OPEN_NODE] > 0);
}

static void t_two_jobs_get_the_same_order_as_in_placerule(ctest_t *test) {
    static const uint32_t works[WORKS] = {0, SMALL_MS, PLACERULE_GUESS_MS, LARGE_MS, UINT32_MAX};
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < QUESTIONS; index++) {
        placerule_job plain[2] = {{0}, {0}};
        nodeplace_job jobs[2];
        plain[0].number = 1u + drawn(&random, 9);
        plain[1].number = plain[0].number + 1u;
        for (uint32_t side = 0; side < 2; side++) {
            plain[side].processor_ms = works[drawn(&random, WORKS - 1)];
            plain[side].guessed = plain[side].processor_ms == UINT32_MAX;
            plain[side].wait_ms = drawn(&random, 3) * PLACERULE_AGING_MS;
            jobs[side] = (nodeplace_job){.number = plain[side].number, .waited_ms = plain[side].wait_ms,
                                         .processor_ms = plain[side].processor_ms};
        }
        CHECK(test, nodeplace_least_before(&jobs[0], &jobs[1]) == placerule_before(&plain[0], &plain[1]));
        CHECK(test, nodeplace_least_before(&jobs[1], &jobs[0]) == placerule_before(&plain[1], &plain[0]));
    }
}

static void t_equal_jobs_go_by_their_whole_number(ctest_t *test) {
    nodeplace_job low = {.number = 7};
    nodeplace_job high = {.number = (1ull << 32u) + 5u};
    CHECK(test, nodeplace_least_before(&low, &high));
    CHECK(test, !nodeplace_least_before(&high, &low));
    CHECK(test, !nodeplace_least_before(&low, &low));
}

CTEST_SUITE("nodeplace_least",
            {"the_smaller_job_goes_first_and_the_older_one_catches_up", t_the_smaller_job_goes_first_and_the_older_one_catches_up},
            {"jobs_without_a_known_time_keep_their_order", t_jobs_without_a_known_time_keep_their_order},
            {"a_job_without_a_known_time_counts_as_120_seconds", t_a_job_without_a_known_time_counts_as_120_seconds},
            {"the_longest_known_time_is_no_guess", t_the_longest_known_time_is_no_guess},
            {"the_wait_ends_at_the_time_of_the_event", t_the_wait_ends_at_the_time_of_the_event},
            {"a_wait_of_many_weeks_is_not_cut", t_a_wait_of_many_weeks_is_not_cut},
            {"an_empty_node_takes_a_job_with_too_many_threads", t_an_empty_node_takes_a_job_with_too_many_threads},
            {"memory_and_disk_space_are_never_cut_to_the_machine", t_memory_and_disk_space_are_never_cut_to_the_machine},
            {"a_disk_of_many_tib_is_never_overbooked", t_a_disk_of_many_tib_is_never_overbooked},
            {"a_machine_without_a_size_gets_no_job_also_a_fast_one", t_a_machine_without_a_size_gets_no_job_also_a_fast_one},
            {"the_same_question_gets_the_same_answer_as_placerule", t_the_same_question_gets_the_same_answer_as_placerule},
            {"two_jobs_get_the_same_order_as_in_placerule", t_two_jobs_get_the_same_order_as_in_placerule},
            {"equal_jobs_go_by_their_whole_number", t_equal_jobs_go_by_their_whole_number})
