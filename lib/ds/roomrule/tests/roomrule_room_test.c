#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/roomrule/tests/roomrule_kit.h"

enum { CLAIM_FIGURES = 6, CLAIMS = 4, SINGLE = 7, ALL_FIGURES = CLAIM_FIGURES * CLAIMS + SINGLE, DIMENSIONS = 5 };

static roomrule_job g_jobs[2];
static roomrule_machine g_machine;
static uint32_t *g_figures[ALL_FIGURES];

static void machine_with(uint32_t count) {
    g_machine = roomrule_plain_machine();
    g_machine.jobs = g_jobs;
    g_machine.count = count;
}

static roomrule_job job_of(uint32_t booked, uint32_t used, uint32_t age_ms) {
    return (roomrule_job){.booked = roomrule_same_claim(booked), .used = roomrule_same_claim(used), .age_ms = age_ms};
}

static void gives(ctest_t *test, demand_claim room, roomrule_reason closed) {
    roomrule_answer answer = roomrule_room(&g_machine);
    CHECK_EQ_U64(test, answer.room.memory_kib, room.memory_kib);
    CHECK_EQ_U64(test, answer.room.space_kib, room.space_kib);
    CHECK_EQ_U64(test, answer.room.processor_milli, room.processor_milli);
    CHECK_EQ_U64(test, answer.room.disk_operations_per_s, room.disk_operations_per_s);
    CHECK_EQ_U64(test, answer.room.network_kib_per_s, room.network_kib_per_s);
    CHECK_EQ_U64(test, answer.closed, closed);
}

static void gives_each(ctest_t *test, uint32_t room) {
    gives(test, roomrule_same_claim(room), room == 0 ? ROOMRULE_MEMORY : ROOMRULE_OPEN);
}

static void t_an_empty_machine_gives_its_size(ctest_t *test) {
    machine_with(0);
    g_machine.jobs = NULL;
    gives_each(test, 1000);
}

static void t_others_are_subtracted_once(ctest_t *test) {
    machine_with(1);
    g_machine.others = (demand_claim){310, 320, 330, 340, 350, 0};
    g_jobs[0] = job_of(200, 150, 60000);
    gives(test, (demand_claim){490, 480, 470, 460, 450, 0}, ROOMRULE_OPEN);
    g_jobs[0] = job_of(150, 200, 60000);
    gives(test, (demand_claim){490, 480, 470, 460, 450, 0}, ROOMRULE_OPEN);
}

static void t_the_larger_of_the_two_counts_for_each_job(ctest_t *test) {
    machine_with(2);
    g_jobs[0] = job_of(300, 100, 60000);
    g_jobs[1] = job_of(100, 250, 60000);
    gives_each(test, 450);
    g_jobs[1].used = (demand_claim){110, 120, 130, 140, 150, 0};
    gives(test, (demand_claim){590, 580, 570, 560, 550, 0}, ROOMRULE_OPEN);
}

static void t_a_job_that_just_started_counts_with_its_booking(ctest_t *test) {
    machine_with(1);
    g_jobs[0] = job_of(400, 0, 3000);
    gives_each(test, 600);
    g_jobs[0] = job_of(400, DEMAND_UNKNOWN, 0);
    gives_each(test, 600);
    g_jobs[0].age_ms = 10000;
    gives_each(test, 600);
    g_jobs[0].age_ms = 10001;
    gives(test, roomrule_same_claim(0), ROOMRULE_UNKNOWN);
    g_jobs[0] = job_of(400, 500, 3000);
    gives_each(test, 500);
}

static void put_claim(uint32_t **figures, demand_claim *claim) {
    figures[0] = &claim->memory_kib;
    figures[1] = &claim->space_kib;
    figures[2] = &claim->processor_milli;
    figures[3] = &claim->disk_operations_per_s;
    figures[4] = &claim->network_kib_per_s;
    figures[5] = &claim->unknown;
}

static void put_figures(void) {
    uint32_t **single = g_figures + (uint32_t)(CLAIM_FIGURES * CLAIMS);
    put_claim(g_figures, &g_machine.size);
    put_claim(g_figures + 6, &g_machine.others);
    put_claim(g_figures + 12, &g_jobs[1].booked);
    put_claim(g_figures + 18, &g_jobs[1].used);
    single[0] = &g_machine.limits.ceiling_memory_kib;
    single[1] = &g_machine.limits.ceiling_space_kib;
    single[2] = &g_machine.limits.reserve_memory_kib;
    single[3] = &g_machine.limits.reserve_space_kib;
    single[4] = &g_machine.limits.writers;
    single[5] = &g_machine.memory_wait_milli;
    single[6] = &g_machine.disk_wait_milli;
}

static void t_no_figure_means_no_room(ctest_t *test) {
    roomrule_start smallest = {0, 0};
    machine_with(2);
    g_jobs[0] = job_of(1, 1, 60000);
    g_jobs[1] = job_of(1, 1, 60000);
    put_figures();
    gives_each(test, 998);
    for (uint32_t index = 0; index < ALL_FIGURES; index++) {
        uint32_t before = *g_figures[index];
        roomrule_answer answer;
        *g_figures[index] = DEMAND_UNKNOWN;
        gives(test, roomrule_same_claim(0), ROOMRULE_UNKNOWN);
        answer = roomrule_room(&g_machine);
        CHECK_EQ_U64(test, answer.writers, 0);
        CHECK(test, answer.only_small);
        CHECK_EQ_U64(test, roomrule_lets(&answer, &smallest), ROOMRULE_UNKNOWN);
        *g_figures[index] = before;
    }
    gives_each(test, 998);
}

static void t_memory_and_space_stay_below_ceiling_and_reserve(ctest_t *test) {
    machine_with(1);
    g_jobs[0] = job_of(100, 0, 60000);
    g_machine.limits.ceiling_memory_kib = 600;
    g_machine.limits.ceiling_space_kib = 500;
    gives(test, (demand_claim){900, 500, 400, 900, 900, 0}, ROOMRULE_OPEN);
    g_machine.limits.reserve_memory_kib = 450;
    g_machine.limits.reserve_space_kib = 560;
    gives(test, (demand_claim){900, 450, 340, 900, 900, 0}, ROOMRULE_OPEN);
    g_jobs[0].booked.memory_kib = 549;
    gives(test, (demand_claim){900, 1, 340, 900, 900, 0}, ROOMRULE_OPEN);
    g_jobs[0].booked.memory_kib = 550;
    gives(test, (demand_claim){900, 0, 340, 900, 900, 0}, ROOMRULE_MEMORY);
}

static void t_others_use_the_size_and_not_the_ceiling(ctest_t *test) {
    machine_with(1);
    g_jobs[0] = job_of(100, 0, 60000);
    g_machine.limits.ceiling_memory_kib = 600;
    g_machine.limits.ceiling_space_kib = 600;
    g_machine.limits.reserve_memory_kib = 100;
    g_machine.limits.reserve_space_kib = 100;
    g_machine.others = roomrule_same_claim(300);
    gives(test, (demand_claim){600, 500, 500, 600, 600, 0}, ROOMRULE_OPEN);
    g_machine.others = roomrule_same_claim(301);
    gives(test, (demand_claim){599, 499, 499, 599, 599, 0}, ROOMRULE_OPEN);
}

static void t_a_closed_dimension_has_its_word(ctest_t *test) {
    static const roomrule_reason words[DIMENSIONS] = {ROOMRULE_MEMORY, ROOMRULE_SPACE, ROOMRULE_PROCESSOR, ROOMRULE_DISK, ROOMRULE_NETWORK};
    machine_with(0);
    put_figures();
    for (uint32_t back = 1; back <= DIMENSIONS; back++) {
        uint32_t index = DIMENSIONS - back;
        uint32_t *others = g_figures[CLAIM_FIGURES + index];
        *others = 999;
        CHECK(test, roomrule_room(&g_machine).closed != words[index]);
        *others = 1000;
        CHECK_EQ_U64(test, roomrule_room(&g_machine).closed, words[index]);
    }
}

static void t_the_largest_values_do_not_overflow(ctest_t *test) {
    machine_with(2);
    g_machine.size = roomrule_same_claim(DEMAND_LARGEST);
    g_machine.limits.ceiling_memory_kib = DEMAND_LARGEST;
    g_machine.limits.ceiling_space_kib = DEMAND_LARGEST;
    g_jobs[0] = job_of(1, 0, 60000);
    g_jobs[1] = job_of(1, 0, 60000);
    gives_each(test, DEMAND_LARGEST - 2u);
    g_jobs[0] = job_of(DEMAND_LARGEST, 0, 60000);
    g_jobs[1] = job_of(DEMAND_LARGEST, 0, 60000);
    gives_each(test, 0);
    machine_with(1);
    g_jobs[0] = job_of(3, 0, 60000);
    g_machine.others = roomrule_same_claim(DEMAND_LARGEST);
    g_machine.limits.reserve_memory_kib = 3;
    g_machine.limits.reserve_space_kib = 3;
    gives_each(test, 0);
}

static void t_memory_pressure_lets_only_the_smallest_in(ctest_t *test) {
    roomrule_start small = {262143, 0};
    roomrule_start usual = {262144, 0};
    roomrule_answer answer;
    machine_with(0);
    g_machine.memory_wait_milli = 100;
    answer = roomrule_room(&g_machine);
    CHECK_EQ_U64(test, roomrule_lets(&answer, &usual), ROOMRULE_OPEN);
    g_machine.memory_wait_milli = 101;
    answer = roomrule_room(&g_machine);
    CHECK_EQ_U64(test, roomrule_lets(&answer, &usual), ROOMRULE_MEMORY_PRESSURE);
    CHECK_EQ_U64(test, roomrule_lets(&answer, &small), ROOMRULE_OPEN);
    gives_each(test, 1000);
}

CTEST_SUITE("roomrule_room",
            {"an_empty_machine_gives_its_size", t_an_empty_machine_gives_its_size},
            {"others_are_subtracted_once", t_others_are_subtracted_once},
            {"the_larger_of_the_two_counts_for_each_job", t_the_larger_of_the_two_counts_for_each_job},
            {"a_job_that_just_started_counts_with_its_booking", t_a_job_that_just_started_counts_with_its_booking},
            {"no_figure_means_no_room", t_no_figure_means_no_room},
            {"memory_and_space_stay_below_ceiling_and_reserve", t_memory_and_space_stay_below_ceiling_and_reserve},
            {"others_use_the_size_and_not_the_ceiling", t_others_use_the_size_and_not_the_ceiling},
            {"a_closed_dimension_has_its_word", t_a_closed_dimension_has_its_word},
            {"the_largest_values_do_not_overflow", t_the_largest_values_do_not_overflow},
            {"memory_pressure_lets_only_the_smallest_in", t_memory_pressure_lets_only_the_smallest_in})
