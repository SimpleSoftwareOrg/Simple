#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/placerule/tests/placerule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { MACHINES = 6, QUESTIONS = 10000, SEED = 938, SMALL = 12, REASONS = PLACERULE_NETWORK + 1, OFTEN = 100 };

static placerule_machine g_machines[MACHINES];

static placerule_question question_of(uint32_t count) {
    placerule_question question = {.machines = g_machines, .count = count, .job = kit_job()};
    for (uint32_t index = 0; index < MACHINES; index++) g_machines[index] = kit_machine();
    return question;
}

static void expect(ctest_t *test, const placerule_question *question, uint32_t machine, placerule_reason reason) {
    placerule_answer answer = placerule_least_loaded(question);
    CHECK_EQ_U64(test, answer.machine, machine);
    CHECK_EQ_U64(test, answer.reason, reason);
}

static void t_the_lowest_share_after_placing_wins(ctest_t *test) {
    placerule_question question = question_of(3);
    g_machines[0].booked.processor_milli = 4000;
    g_machines[1].booked.processor_milli = 3000;
    g_machines[2].booked.processor_milli = 3500;
    expect(test, &question, 1, PLACERULE_FITS);
    g_machines[2].size.processor_milli = 24000;
    expect(test, &question, 2, PLACERULE_FITS);
}

static void t_the_share_counts_the_new_job(ctest_t *test) {
    placerule_question question = question_of(2);
    g_machines[0].size.processor_milli = 4000;
    g_machines[1].booked.processor_milli = 1200;
    expect(test, &question, 1, PLACERULE_FITS);
}

static void t_equal_shares_go_to_the_lower_number(ctest_t *test) {
    placerule_question question = question_of(MACHINES);
    expect(test, &question, 0, PLACERULE_FITS);
    g_machines[0].open = false;
    expect(test, &question, 1, PLACERULE_FITS);
}

static void t_a_machine_without_processors_comes_last(ctest_t *test) {
    placerule_question question = question_of(2);
    g_machines[0].size.processor_milli = 0;
    expect(test, &question, 1, PLACERULE_FITS);
    g_machines[1].open = false;
    expect(test, &question, 0, PLACERULE_FITS);
}

static void t_none_names_the_reason_that_came_furthest(ctest_t *test) {
    placerule_question question = question_of(3);
    g_machines[0].booked.processor_milli = 12000;
    g_machines[1].open = false;
    g_machines[2].booked.memory_kib = 1000;
    expect(test, &question, PLACERULE_NO_MACHINE, PLACERULE_PROCESSOR);
    question.job.claim.memory_kib = 1001;
    expect(test, &question, PLACERULE_NO_MACHINE, PLACERULE_MEMORY);
    question.count = 0;
    expect(test, &question, PLACERULE_NO_MACHINE, PLACERULE_NOT_OPEN);
}

static void t_a_hard_figure_over_the_size_is_never_placed(ctest_t *test) {
    placerule_question question = question_of(MACHINES);
    question.job.claim.memory_kib = 1001;
    expect(test, &question, PLACERULE_NO_MACHINE, PLACERULE_MEMORY);
    question.job.claim.memory_kib = 1000;
    question.job.claim.space_kib = 501;
    expect(test, &question, PLACERULE_NO_MACHINE, PLACERULE_SPACE);
    question.job.claim.space_kib = 500;
    expect(test, &question, 0, PLACERULE_FITS);
}

static uint32_t small(simrng_t *random, uint32_t most) {
    return (uint32_t)simrng_below(random, (uint64_t)most + 1u);
}

static demand_claim random_claim(simrng_t *random, uint32_t most) {
    return (demand_claim){small(random, most), small(random, most), small(random, most), small(random, most), small(random, most), 0};
}

static placerule_machine random_machine(simrng_t *random) {
    return (placerule_machine){
        .size = random_claim(random, SMALL),
        .booked = random_claim(random, SMALL / 3),
        .held_space_kib = small(random, 2),
        .burst_kib = {small(random, 2), small(random, 2)},
        .open = small(random, 4) != 0,
    };
}

static void t_no_answer_breaks_a_rule(ctest_t *test) {
    uint32_t seen[REASONS] = {0};
    uint32_t wrong = 0;
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t number = 0; number < QUESTIONS; number++) {
        placerule_question question = question_of(small(&random, MACHINES));
        placerule_answer answer;
        for (uint32_t index = 0; index < MACHINES; index++) g_machines[index] = random_machine(&random);
        question.job.claim = random_claim(&random, SMALL / 2);
        question.job.burst_kib = small(&random, 2);
        answer = placerule_least_loaded(&question);
        wrong += kit_answer_holds(&question, answer) ? 0u : 1u;
        for (uint32_t index = 0; index < question.count; index++) {
            placerule_reason reason = placerule_fits(&g_machines[index], &question.job);
            wrong += reason == kit_plain_fits(&g_machines[index], &question.job) ? 0u : 1u;
            seen[reason]++;
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
    for (uint32_t reason = 0; reason < REASONS; reason++) CHECK(test, seen[reason] > OFTEN);
}

CTEST_SUITE("placerule_place",
            {"the_lowest_share_after_placing_wins", t_the_lowest_share_after_placing_wins},
            {"the_share_counts_the_new_job", t_the_share_counts_the_new_job},
            {"equal_shares_go_to_the_lower_number", t_equal_shares_go_to_the_lower_number},
            {"a_machine_without_processors_comes_last", t_a_machine_without_processors_comes_last},
            {"none_names_the_reason_that_came_furthest", t_none_names_the_reason_that_came_furthest},
            {"a_hard_figure_over_the_size_is_never_placed", t_a_hard_figure_over_the_size_is_never_placed},
            {"no_answer_breaks_a_rule", t_no_answer_breaks_a_rule})
