#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/placerule/tests/placerule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { MACHINES = 6, QUESTIONS = 10000, SEED = 938, SMALL = 12, REASONS = PLACERULE_NETWORK + 1, OFTEN = 100, SPEEDS = 5 };

static placerule_machine g_machines[MACHINES];

static placerule_question question_of(uint32_t count) {
    placerule_question question = {.machines = g_machines, .count = count, .job = placerule_kit_job()};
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

static void two_speeds(uint32_t first_milli, uint32_t second_milli) {
    g_machines[0].speed_milli = first_milli;
    g_machines[1].speed_milli = second_milli;
}

static void t_a_faster_machine_with_room_is_taken_first(ctest_t *test) {
    placerule_question question = question_of(2);
    two_speeds(700, 1000);
    g_machines[1].booked.processor_milli = 4000;
    expect(test, &question, 1, PLACERULE_FITS);
    two_speeds(1000, 700);
    g_machines[0].booked.processor_milli = 4000;
    g_machines[1].booked.processor_milli = 0;
    expect(test, &question, 0, PLACERULE_FITS);
}

static void t_a_full_fast_machine_does_not_win_against_an_empty_slow_one(ctest_t *test) {
    placerule_question question = question_of(2);
    two_speeds(1000, 700);
    g_machines[0].booked.processor_milli = 10000;
    expect(test, &question, 1, PLACERULE_FITS);
    two_speeds(700, 1000);
    g_machines[0].booked.processor_milli = 0;
    g_machines[1].booked.processor_milli = 10000;
    expect(test, &question, 0, PLACERULE_FITS);
}

static void t_a_machine_slows_down_above_half_of_its_processor(ctest_t *test) {
    placerule_question question = question_of(2);
    two_speeds(1000, 999);
    g_machines[0].booked.processor_milli = 4000;
    expect(test, &question, 0, PLACERULE_FITS);
    g_machines[0].booked.processor_milli = 4007;
    expect(test, &question, 1, PLACERULE_FITS);
    two_speeds(1000, 500);
    g_machines[0].booked.processor_milli = 9999;
    expect(test, &question, 0, PLACERULE_FITS);
    g_machines[0].booked.processor_milli = 10000;
    expect(test, &question, 1, PLACERULE_FITS);
}

static void t_two_busy_machines_compare_share_and_speed(ctest_t *test) {
    placerule_question question = question_of(2);
    two_speeds(1000, 900);
    g_machines[0].booked.processor_milli = 8000;
    g_machines[1].booked.processor_milli = 7100;
    expect(test, &question, 0, PLACERULE_FITS);
    g_machines[1].booked.processor_milli = 6900;
    expect(test, &question, 1, PLACERULE_FITS);
    g_machines[1].booked.processor_milli = 7000;
    expect(test, &question, 1, PLACERULE_FITS);
}

static void t_an_unknown_speed_counts_as_1000(ctest_t *test) {
    placerule_question question = question_of(2);
    two_speeds(999, 0);
    expect(test, &question, 1, PLACERULE_FITS);
    two_speeds(0, 1001);
    expect(test, &question, 1, PLACERULE_FITS);
    two_speeds(1000, 0);
    expect(test, &question, 0, PLACERULE_FITS);
}

static void t_the_largest_sizes_and_speeds_do_not_overflow(ctest_t *test) {
    placerule_question question = question_of(2);
    for (uint32_t index = 0; index < 2; index++) g_machines[index].size.processor_milli = UINT32_MAX;
    question.job.claim.processor_milli = UINT32_MAX;
    two_speeds(UINT32_MAX - 1u, UINT32_MAX);
    expect(test, &question, 1, PLACERULE_FITS);
    two_speeds(UINT32_MAX, UINT32_MAX - 1u);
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

static uint32_t random_speed(simrng_t *random) {
    static const uint32_t speeds[SPEEDS] = {0, 500, 700, 1000, 1400};
    return speeds[simrng_below(random, SPEEDS)];
}

static void random_question(simrng_t *random, placerule_question *question) {
    *question = question_of(small(random, MACHINES));
    for (uint32_t index = 0; index < MACHINES; index++) {
        g_machines[index] = random_machine(random);
        g_machines[index].speed_milli = random_speed(random);
    }
    question->job.claim = random_claim(random, SMALL / 2);
    question->job.burst_kib = small(random, 2);
}

static void t_with_one_speed_the_lowest_share_wins_as_before(ctest_t *test) {
    uint32_t wrong = 0;
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t number = 0; number < QUESTIONS; number++) {
        placerule_question question;
        random_question(&random, &question);
        for (uint32_t index = 1; index < MACHINES; index++) g_machines[index].speed_milli = g_machines[0].speed_milli;
        wrong += kit_lowest_share_holds(&question, placerule_least_loaded(&question)) ? 0u : 1u;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static bool is_a_tie(const placerule_question *question, uint32_t left, uint32_t right) {
    static placerule_machine pair[3];
    placerule_question two = {pair, 2, question->job};
    placerule_question turned = {pair + 1, 2, question->job};
    pair[0] = question->machines[left];
    pair[1] = question->machines[right];
    pair[2] = question->machines[left];
    return placerule_least_loaded(&two).machine == 0 && placerule_least_loaded(&turned).machine == 0;
}

static void random_processors(simrng_t *random, placerule_question *question) {
    *question = question_of(2u + small(random, MACHINES - 2));
    question->job.claim.processor_milli = 1u + small(random, SMALL / 2);
    for (uint32_t index = 0; index < MACHINES; index++) {
        g_machines[index].size.processor_milli = SMALL / 2 * (1u + small(random, 2));
        g_machines[index].booked.processor_milli = small(random, SMALL);
        g_machines[index].speed_milli = random_speed(random);
    }
}

static placerule_answer answer_when_turned(const placerule_question *question) {
    static placerule_machine turned[MACHINES];
    placerule_question other = {turned, question->count, question->job};
    placerule_answer answer;
    for (uint32_t index = 0; index < question->count; index++) turned[index] = question->machines[question->count - 1u - index];
    answer = placerule_least_loaded(&other);
    if (answer.machine != PLACERULE_NO_MACHINE) answer.machine = question->count - 1u - answer.machine;
    return answer;
}

static void t_the_order_of_the_machines_changes_nothing_but_ties(ctest_t *test) {
    uint32_t wrong = 0;
    uint32_t ties = 0;
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t number = 0; number < QUESTIONS; number++) {
        placerule_question question;
        placerule_answer answer;
        placerule_answer again;
        random_processors(&random, &question);
        answer = placerule_least_loaded(&question);
        again = answer_when_turned(&question);
        wrong += answer.reason == again.reason ? 0u : 1u;
        if (answer.machine == again.machine) continue;
        ties++;
        if (answer.machine == PLACERULE_NO_MACHINE || again.machine == PLACERULE_NO_MACHINE) wrong++;
        else wrong += is_a_tie(&question, answer.machine, again.machine) ? 0u : 1u;
    }
    CHECK_EQ_U64(test, wrong, 0);
    CHECK(test, ties > OFTEN);
}

static void t_no_answer_breaks_a_rule(ctest_t *test) {
    uint32_t seen[REASONS] = {0};
    uint32_t wrong = 0;
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t number = 0; number < QUESTIONS; number++) {
        placerule_question question;
        placerule_answer answer;
        random_question(&random, &question);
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
            {"a_faster_machine_with_room_is_taken_first", t_a_faster_machine_with_room_is_taken_first},
            {"a_full_fast_machine_does_not_win_against_an_empty_slow_one", t_a_full_fast_machine_does_not_win_against_an_empty_slow_one},
            {"a_machine_slows_down_above_half_of_its_processor", t_a_machine_slows_down_above_half_of_its_processor},
            {"two_busy_machines_compare_share_and_speed", t_two_busy_machines_compare_share_and_speed},
            {"an_unknown_speed_counts_as_1000", t_an_unknown_speed_counts_as_1000},
            {"the_largest_sizes_and_speeds_do_not_overflow", t_the_largest_sizes_and_speeds_do_not_overflow},
            {"none_names_the_reason_that_came_furthest", t_none_names_the_reason_that_came_furthest},
            {"a_hard_figure_over_the_size_is_never_placed", t_a_hard_figure_over_the_size_is_never_placed},
            {"with_one_speed_the_lowest_share_wins_as_before", t_with_one_speed_the_lowest_share_wins_as_before},
            {"the_order_of_the_machines_changes_nothing_but_ties", t_the_order_of_the_machines_changes_nothing_but_ties},
            {"no_answer_breaks_a_rule", t_no_answer_breaks_a_rule})
