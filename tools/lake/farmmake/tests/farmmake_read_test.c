#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/farmmake/tests/farmmake_kit.h"

enum { HOUR_MS = 3600000, MEMORY_FOR_A_CORE = 1048576 };

static const farmmake_kit_files *day_of(ctest_t *test, uint32_t slot, farmmake_request day) {
    const farmmake_kit_files *files = farmmake_kit_read(slot, &day, 20);
    CHECK(test, files != NULL);
    farmmake_kit_require(files != NULL);
    CHECK_EQ_U64(test, files->jobs.count, day.jobs);
    return files;
}

static void t_the_reader_takes_every_file(ctest_t *test) {
    for (uint32_t seed = 0; seed < 200; seed++) {
        farmmake_request day = farmmake_kit_day(seed, 500, 1u + seed % FARMMAKE_CLASSES, 0);
        const farmmake_kit_files *files = farmmake_kit_read(0, &day, 1u + seed % FARMMAKE_MACHINES);
        CHECK(test, files != NULL);
        if (files == NULL) return;
        CHECK_EQ_U64(test, files->machines.count, 1u + seed % FARMMAKE_MACHINES);
        CHECK_EQ_U64(test, files->classes.count, day.classes);
        CHECK_EQ_U64(test, files->jobs.count, 500);
        for (uint32_t figure = 0; figure < COSTBOOK_FIGURES; figure++) CHECK_EQ_U64(test, files->jobs.known[figure], 500);
    }
}

static void figures_agree(ctest_t *test, const placereplay_job *part, const placereplay_job *whole) {
    uint32_t some[COSTBOOK_ANSWERS];
    uint32_t every[COSTBOOK_ANSWERS];
    memcpy(some, &part->used, sizeof some);
    memcpy(every, &whole->used, sizeof every);
    CHECK(test, part->asked_ms == whole->asked_ms && part->kind == whole->kind && part->job_class == whole->job_class);
    for (uint32_t figure = 0; figure < COSTBOOK_FIGURES; figure++) {
        CHECK(test, some[figure] != 0 && every[figure] != 0 && every[figure] != DEMAND_UNKNOWN);
        CHECK(test, some[figure] == every[figure] || some[figure] == DEMAND_UNKNOWN);
    }
}

static void t_left_out_figures_are_empty_and_never_zero(ctest_t *test) {
    static const uint32_t known[COSTBOOK_FIGURES] = {200, 200, 126, 132, 137, 143, 141};
    const farmmake_kit_files *part = day_of(test, 0, farmmake_kit_day(1, 200, 8, 30));
    const farmmake_kit_files *whole = day_of(test, 1, farmmake_kit_day(1, 200, 8, 0));
    CHECK(test, part != whole);
    CHECK_EQ_MEM(test, part->jobs.known, sizeof part->jobs.known, known, sizeof known);
    for (uint32_t index = 0; index < 200; index++) figures_agree(test, &part->jobs.rows[index], &whole->jobs.rows[index]);
}

static void t_all_five_figures_can_be_left_out(ctest_t *test) {
    static const uint32_t known[COSTBOOK_FIGURES] = {200, 200, 0, 0, 0, 0, 0};
    const farmmake_kit_files *files = day_of(test, 0, farmmake_kit_day(1, 200, 8, 100));
    CHECK_EQ_MEM(test, files->jobs.known, sizeof files->jobs.known, known, sizeof known);
}

static uint32_t least_memory(const placereplay_jobs *jobs, uint64_t kind) {
    uint32_t least = UINT32_MAX;
    for (uint32_t index = 0; index < jobs->count; index++) {
        const placereplay_job *job = &jobs->rows[index];
        if (job->kind == kind && job->used.memory_kib < least) least = job->used.memory_kib;
    }
    return least;
}

static void t_one_job_in_fifty_has_much_memory(ctest_t *test) {
    for (uint32_t seed = 0; seed < 2; seed++) {
        const placereplay_jobs *jobs = &day_of(test, 0, farmmake_kit_day(seed, 1000, 1, 0))->jobs;
        uint32_t much = 0;
        for (uint32_t index = 0; index < jobs->count; index++) {
            const placereplay_job *job = &jobs->rows[index];
            much += job->used.memory_kib > 2u * least_memory(jobs, job->kind) ? 1u : 0u;
        }
        CHECK_EQ_U64(test, much, 20);
    }
}

static uint32_t jobs_before(const placereplay_jobs *jobs, uint64_t end_ms) {
    uint32_t count = 0;
    while (count < jobs->count && jobs->rows[count].asked_ms < end_ms) count++;
    return count;
}

static void t_the_three_patterns_differ(ctest_t *test) {
    static const uint32_t before_eight[] = {67, 25, 80};
    static const uint32_t before_eleven[] = {92, 125, 120};
    for (uint32_t seed = 0; seed < 3; seed++) {
        const placereplay_jobs *jobs = &day_of(test, 0, farmmake_kit_day(seed, 200, 8, 0))->jobs;
        CHECK_EQ_U64(test, jobs_before(jobs, 8u * HOUR_MS), before_eight[seed]);
        CHECK_EQ_U64(test, jobs_before(jobs, 11u * HOUR_MS), before_eleven[seed]);
        CHECK_EQ_U64(test, jobs_before(jobs, 24u * HOUR_MS), 200);
    }
}

static void t_a_wave_has_equal_jobs(ctest_t *test) {
    static const uint64_t kinds[] = {15, 59, 24, 33, 57};
    const placereplay_jobs *jobs = &day_of(test, 0, farmmake_kit_day(2, 200, 8, 0))->jobs;
    for (uint32_t index = 0; index < 200; index++) CHECK_EQ_U64(test, jobs->rows[index].kind, kinds[index / 40u]);
}

static void t_most_jobs_are_short(ctest_t *test) {
    const placereplay_jobs *jobs = &day_of(test, 0, farmmake_kit_day(0, 10000, 8, 0))->jobs;
    uint32_t longs = 0;
    for (uint32_t index = 0; index < jobs->count; index++) {
        bool is_long = jobs->rows[index].kind % FARMMAKE_KINDS == 0;
        CHECK(test, is_long == (jobs->rows[index].used.run_ms > 75000));
        longs += is_long ? 1u : 0u;
    }
    CHECK(test, longs > 900 && longs < 1100);
}

static void t_one_machine_in_five_is_poor(ctest_t *test) {
    for (uint32_t seed = 0; seed < 200; seed++) {
        const placereplay_machine *rows = day_of(test, 0, farmmake_kit_day(seed, 1, 1, 0))->machines.rows;
        uint32_t little = 0;
        uint32_t slow = 0;
        for (uint32_t index = 0; index < 20; index++) {
            little += rows[index].size.memory_kib / (rows[index].size.processor_milli / 1000u) == MEMORY_FOR_A_CORE ? 1u : 0u;
            slow += rows[index].size.disk_operations_per_s == 300 ? 1u : 0u;
            CHECK(test, rows[index].speed_milli >= 500 && rows[index].speed_milli <= 2000);
        }
        CHECK_EQ_U64(test, little, 4);
        CHECK_EQ_U64(test, slow, 4);
        CHECK(test, rows[0].size.processor_milli == 16000 && rows[0].speed_milli == 1000 && rows[0].size.memory_kib == 67108864);
    }
}

CTEST_SUITE("farmmake_read",
            {"the_reader_takes_every_file", t_the_reader_takes_every_file},
            {"left_out_figures_are_empty_and_never_zero", t_left_out_figures_are_empty_and_never_zero},
            {"all_five_figures_can_be_left_out", t_all_five_figures_can_be_left_out},
            {"one_job_in_fifty_has_much_memory", t_one_job_in_fifty_has_much_memory},
            {"the_three_patterns_differ", t_the_three_patterns_differ},
            {"a_wave_has_equal_jobs", t_a_wave_has_equal_jobs},
            {"most_jobs_are_short", t_most_jobs_are_short},
            {"one_machine_in_five_is_poor", t_one_machine_in_five_is_poor})
