#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/moverule/moverule.h"
#include "lib/sim/placesim/tests/placesim_moving_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { NOTES = 4, LINK = 1000, DAY_LINK = 10000, DAY_SET = 1000000, DAY_SETS = 4, KIB = 1024 };

typedef struct choice_note {
    uint64_t missing_bytes[2];
    uint64_t link_bytes_per_s[2];
    uint64_t input_bytes;
    uint32_t run_ms;
} choice_note;

static placesim_result g_result;
static choice_note g_notes[NOTES];
static uint32_t g_noted;

static placerule_answer note_and_take_the_first(const placesim_choice *choice) {
    choice_note *note = &g_notes[g_noted % NOTES];
    for (uint32_t index = 0; index < 2; index++) {
        note->missing_bytes[index] = choice->missing_bytes[index];
        note->link_bytes_per_s[index] = choice->link_bytes_per_s[index];
    }
    note->input_bytes = choice->input_bytes;
    note->run_ms = choice->run_ms;
    g_noted++;
    return (placerule_answer){0, PLACERULE_FITS};
}

static placerule_answer earliest_end(const placesim_choice *choice) {
    static moverule_machine machines[PLACESIM_MACHINES];
    moverule_question question = {machines, choice->place.count, {choice->input_bytes, choice->run_ms}};
    moverule_answer answer;
    for (uint32_t index = 0; index < question.count; index++) {
        const placerule_machine *seen = &choice->place.machines[index];
        machines[index] = (moverule_machine){.missing_bytes = choice->missing_bytes[index],
                                             .link_bytes_per_s = choice->link_bytes_per_s[index],
                                             .speed_milli = seen->speed_milli,
                                             .open = seen->open,
                                             .fits = placerule_fits(seen, &choice->place.job) == PLACERULE_FITS};
    }
    answer = moverule_place(&question);
    return (placerule_answer){answer.machine, answer.machine == MOVERULE_NO_MACHINE ? PLACERULE_MEMORY : PLACERULE_FITS};
}

static void note_is(ctest_t *test, uint32_t place, choice_note wanted) {
    CHECK_EQ_U64(test, g_notes[place].missing_bytes[0], wanted.missing_bytes[0]);
    CHECK_EQ_U64(test, g_notes[place].missing_bytes[1], wanted.missing_bytes[1]);
    CHECK_EQ_U64(test, g_notes[place].link_bytes_per_s[0], wanted.link_bytes_per_s[0]);
    CHECK_EQ_U64(test, g_notes[place].link_bytes_per_s[1], wanted.link_bytes_per_s[1]);
    CHECK_EQ_U64(test, g_notes[place].input_bytes, wanted.input_bytes);
    CHECK_EQ_U64(test, g_notes[place].run_ms, 1000);
}

static void t_the_rule_sees_what_is_missing_and_what_the_link_has_left(ctest_t *test) {
    placesim_moving_begin()->place = note_and_take_the_first;
    (void)placesim_moving_machine((placesim_pace){.link_kib_per_s = LINK, .keep_s = 60});
    (void)placesim_moving_machine((placesim_pace){.keep_s = 60});
    placesim_moving_set(5000);
    (void)placesim_moving_job(0, 1, 0);
    (void)placesim_moving_job(2000, 1, 0);
    (void)placesim_moving_job(66000, 1, 0);
    (void)placesim_moving_job(66000, 0, 0);
    g_noted = 0;
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_noted, 4);
    note_is(test, 0, (choice_note){{5120000, 5120000}, {1024000, 1000000000000000}, 5120000, 0});
    note_is(test, 1, (choice_note){{3072000, 5120000}, {512000, 1000000000000000}, 5120000, 0});
    note_is(test, 2, (choice_note){{5120000, 5120000}, {1024000, 1000000000000000}, 5120000, 0});
    note_is(test, 3, (choice_note){{0, 0}, {512000, 1000000000000000}, 0, 0});
}

static void invented_day(void) {
    static const uint32_t cores[] = {8000, 8000, 16000};
    static const uint32_t speeds[] = {1000, 1000, 1500};
    for (uint32_t index = 0; index < 3; index++) {
        placesim_machine *machine = placesim_moving_machine((placesim_pace){.link_kib_per_s = DAY_LINK, .keep_s = 3600});
        machine->size.processor_milli = cores[index];
        machine->size.space_kib = 100000000;
        machine->speed_milli = speeds[index];
    }
    for (uint32_t set = 0; set < DAY_SETS; set++) placesim_moving_set(DAY_SET);
    for (uint32_t index = 0; index < KIT_JOBS; index++) {
        demand *truth = placesim_moving_job((uint64_t)index * 5000, 1 + index % DAY_SETS, 0);
        truth->run_ms = 20000;
        truth->processor_ms = 40000;
    }
}

static void t_moverule_beats_the_blind_choice_when_files_are_large(ctest_t *test) {
    (void)placesim_moving_begin();
    invented_day();
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 166965);
    CHECK_EQ_U64(test, g_result.ninety_ms, 380505);
    placesim_moving_begin()->place = earliest_end;
    invented_day();
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 68684);
    CHECK_EQ_U64(test, g_result.ninety_ms, 209261);
}

static uint32_t below(simrng_t *random, uint32_t limit) {
    return simrng_below(random, limit) & UINT32_MAX;
}

static void random_list(uint64_t seed, uint32_t limits) {
    simrng_t random;
    uint64_t asked_ms = 0;
    simrng_seed(&random, seed);
    (void)placesim_moving_begin();
    for (uint32_t set = 0; set < PLACESIM_MOVING_SETS; set++) placesim_moving_set(below(&random, 3000));
    for (uint32_t index = 0; index < 3; index++) {
        placesim_pace pace;
        pace.disk_operations_per_s = below(&random, 200) * limits;
        pace.disk_kib_per_s = below(&random, 2000) * limits;
        pace.link_kib_per_s = below(&random, 2000) * limits;
        pace.keep_s = below(&random, 20);
        placesim_moving_machine(pace)->size.space_kib = 1000 + below(&random, 6000);
    }
    for (uint32_t index = 0; index < KIT_JOBS; index++) {
        demand *truth;
        asked_ms += below(&random, 900);
        truth = placesim_moving_job(asked_ms, below(&random, PLACESIM_MOVING_SETS + 1) * limits, 1);
        truth->space_kib = below(&random, 900);
        truth->disk_operations = below(&random, 300);
        truth->disk_kib = below(&random, 3000);
        truth->network_kib = below(&random, 3000);
    }
}

static void t_every_job_ends_once_in_100_random_lists_with_files(ctest_t *test) {
    uint64_t moved = 0;
    uint64_t lost_ms = 0;
    for (uint64_t seed = 1; seed <= 100; seed++) {
        random_list(seed, 1);
        CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
        CHECK_EQ_U64(test, g_result.ended + g_result.never_fits, KIT_JOBS);
        CHECK_EQ_U64(test, g_result.idle_while_fitting_ms + g_result.booked_above_size + g_result.left_waiting, 0);
        for (uint32_t index = 0; index < 3; index++) moved += placesim_moving_loads()->moved_bytes[index];
        lost_ms += placesim_moving_loads()->disk_lost_ms;
    }
    CHECK_EQ_U64(test, moved, 8063605760);
    CHECK_EQ_U64(test, lost_ms, 404867807);
}

static void t_without_limits_and_sets_nothing_changes(ctest_t *test) {
    placesim_result plain;
    for (uint64_t seed = 1; seed <= 100; seed++) {
        random_list(seed, 0);
        CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
        CHECK_EQ_U64(test, placesim_moving_loads()->disk_lost_ms + placesim_moving_loads()->moved_bytes[0], 0);
        placesim_kit_plan()->moving = NULL;
        CHECK_EQ_U64(test, placesim_moving_run(&plain), PLACESIM_OK);
        CHECK_EQ_MEM(test, &g_result, sizeof g_result, &plain, sizeof plain);
    }
}

static placesim_rc one_reader(uint32_t disk_kib, uint32_t disk_kib_per_s, uint32_t jobs) {
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = disk_kib_per_s});
    for (uint32_t index = 0; index < jobs; index++) placesim_moving_reader(0, disk_kib);
    return placesim_moving_run(&g_result);
}

static void t_a_plan_with_wrong_sets_or_endless_reading_is_refused(ctest_t *test) {
    placesim_moving *moving = placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){0});
    placesim_moving_set(5);
    (void)placesim_moving_job(0, 2, 0);
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_E_JOB);
    placesim_moving_set(5);
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    moving->set_count = PLACESIM_SETS + 1;
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_E_JOB);
    CHECK_EQ_U64(test, one_reader(274877906, 1, 1), PLACESIM_OK);
    CHECK_EQ_U64(test, one_reader(274877907, 1, 1), PLACESIM_E_JOB);
    CHECK_EQ_U64(test, one_reader(274877907, 1, 0), PLACESIM_OK);
    CHECK_EQ_U64(test, one_reader(DEMAND_LARGEST, 0, 8), PLACESIM_OK);
    CHECK_EQ_U64(test, one_reader(DEMAND_LARGEST, 1000, 65), PLACESIM_E_JOB);
}

static void no_loads(ctest_t *test) {
    const placesim_loads *loads = placesim_moving_loads();
    CHECK_EQ_U64(test, loads->disk_lost_ms, 0);
    CHECK_EQ_U64(test, loads->moved_bytes[0], 0);
    CHECK_EQ_U64(test, loads->written_bytes[0], 0);
}

static void run_with_loads(ctest_t *test) {
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = 1000, .link_kib_per_s = LINK});
    placesim_moving_set(5000);
    placesim_moving_job(0, 1, 7)->disk_kib = 2000;
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_moving_loads()->disk_lost_ms, 1000);
    CHECK_EQ_U64(test, placesim_moving_loads()->moved_bytes[0], 5120000);
    CHECK_EQ_U64(test, placesim_moving_loads()->written_bytes[0], 7168);
}

static void t_an_empty_or_refused_plan_keeps_no_loads_of_the_run_before(ctest_t *test) {
    run_with_loads(test);
    placesim_kit_plan()->job_count = 0;
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    no_loads(test);
    run_with_loads(test);
    (void)placesim_moving_job(0, 2, 0);
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_E_JOB);
    no_loads(test);
}

CTEST_SUITE("placesim_moving",
            {"the_rule_sees_what_is_missing_and_what_the_link_has_left", t_the_rule_sees_what_is_missing_and_what_the_link_has_left},
            {"moverule_beats_the_blind_choice_when_files_are_large", t_moverule_beats_the_blind_choice_when_files_are_large},
            {"every_job_ends_once_in_100_random_lists_with_files", t_every_job_ends_once_in_100_random_lists_with_files},
            {"without_limits_and_sets_nothing_changes", t_without_limits_and_sets_nothing_changes},
            {"a_plan_with_wrong_sets_or_endless_reading_is_refused", t_a_plan_with_wrong_sets_or_endless_reading_is_refused},
            {"an_empty_or_refused_plan_keeps_no_loads_of_the_run_before", t_an_empty_or_refused_plan_keeps_no_loads_of_the_run_before})
