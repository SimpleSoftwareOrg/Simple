#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/placereplay/tests/play_kit.h"

enum { MARGIN = 32768, PUSHED_OUT = 12, MANY_JOBS = 8000, ROWS_OF_MANY = MANY_JOBS - MANY_JOBS / KIT_KIND_EVERY + 1 };

static placereplay_total g_total;
static kit_written g_written;

static void run(ctest_t *test, const placereplay_input *input, placereplay_guess guess) {
    placereplay *work = kit_work();
    work->decisions = NULL;
    CHECK(test, placereplay_lay(work, input, 1));
    CHECK_EQ_U64(test, placereplay_run(work, guess, PLACEREPLAY_LEAST_LOADED, &g_total), PLACEREPLAY_OK);
}

static void memory_is(ctest_t *test, uint32_t job, uint32_t safe_kib, costbook_from from) {
    const placereplay_answer *answer = &kit_work()->answers[job];
    CHECK_EQ_U64(test, answer->value.safe_memory_kib, safe_kib);
    CHECK_EQ_U64(test, answer->source.of[COSTBOOK_SAFE_MEMORY], from);
}

static const char three_jobs[] =
    "0\t7\ttest\tnorth\texit\t1000\t1000\t500000\t\t\t\t\n"
    "5000\t8\ttest\tnorth\texit\t1000\t1000\t400000\t\t\t\t\n"
    "9000\t8\ttest\tnorth\texit\t1000\t1000\t450000\t\t\t\t\n";

static void t_the_first_job_of_a_kind_gets_the_value_of_its_class(ctest_t *test) {
    run(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_STATISTICS);
    memory_is(test, 0, 600000, COSTBOOK_FROM_FIRST);
    memory_is(test, 1, 500000 + MARGIN, COSTBOOK_FROM_CLASS);
    CHECK_EQ_U64(test, kit_work()->answers[1].value.memory_kib, 500000);
    CHECK_EQ_U64(test, kit_work()->answers[2].source.of[COSTBOOK_MEMORY], COSTBOOK_FROM_KIND);
    CHECK_EQ_U64(test, kit_work()->answers[2].value.memory_kib, 400000);
}

static void t_a_fixed_prognosis_learns_nothing(ctest_t *test) {
    run(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_FIXED);
    memory_is(test, 1, 600000, COSTBOOK_FROM_FIRST);
    memory_is(test, 2, 600000, COSTBOOK_FROM_FIRST);
}

static void guesses_are(ctest_t *test, placereplay_input *input, placereplay_guess guess, const char *wanted) {
    run(test, input, guess);
    for (uint32_t job = 0; job < 3; job++) CHECK_EQ_U64(test, kit_work()->answers[job].guessed, wanted[job] == 'g');
}

static void t_only_a_first_value_of_the_processor_time_is_a_guess(ctest_t *test) {
    guesses_are(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_FIXED, "ggg");
    guesses_are(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_STATISTICS, "g--");
    guesses_are(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_TRUE_SPACE, "g--");
    guesses_are(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_ALL_TRUE, "---");
}

static void t_learnt_work_beside_assumed_memory_is_no_guess(ctest_t *test) {
    static const char rows[] =
        "0\t7\ttest\tnorth\texit\t1000\t1000\t\t\t\t\t\n"
        "5000\t7\ttest\tnorth\texit\t1000\t1000\t\t\t\t\t\n"
        "9000\t7\ttest\tnorth\texit\t1000\t1000\t\t\t\t\t\n";
    guesses_are(test, kit_play_input(rows, 1, 1), PLACEREPLAY_STATISTICS, "g--");
    memory_is(test, 1, 600000, COSTBOOK_FROM_FIRST);
}

static void t_a_class_without_a_first_value_is_a_guess_too(ctest_t *test) {
    static placereplay_classes classes;
    placereplay_input *input = kit_play_input(three_jobs, 1, 1);
    classes = *input->classes;
    for (uint32_t row = 0; row < classes.count; row++) classes.rows[row].first.processor_ms = DEMAND_UNKNOWN;
    input->classes = &classes;
    guesses_are(test, input, PLACEREPLAY_STATISTICS, "g--");
    CHECK_EQ_U64(test, kit_work()->answers[0].source.of[COSTBOOK_PROCESSOR], COSTBOOK_FROM_NOTHING);
}

static void t_a_true_prognosis_takes_only_what_it_names(ctest_t *test) {
    run(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_TRUE_SPACE);
    CHECK_EQ_U64(test, kit_work()->answers[0].value.safe_memory_kib, 500000);
    CHECK_EQ_U64(test, kit_work()->answers[0].value.memory_kib, 500000);
    CHECK_EQ_U64(test, kit_work()->answers[0].value.run_ms, 20000);
    CHECK_EQ_U64(test, kit_work()->answers[0].value.safe_space_kib, 20000);
    run(test, kit_play_input(three_jobs, 1, 1), PLACEREPLAY_ALL_TRUE);
    CHECK_EQ_U64(test, kit_work()->answers[0].value.safe_memory_kib, 500000);
    CHECK_EQ_U64(test, kit_work()->answers[0].value.run_ms, 1000);
    CHECK_EQ_U64(test, kit_work()->answers[0].value.processor_ms, 1000);
}

static void t_a_copy_does_not_teach_another_copy(ctest_t *test) {
    static const char rows[] =
        "0\t7\ttest\tnorth\texit\t10\t10\t500000\t\t\t\t\n"
        "900000\t\ttest\tnorth\texit\t10\t10\t\t\t\t\t\n";
    const placereplay *work = kit_work();
    uint32_t seen = 0;
    run(test, kit_play_input(rows, 3, 1), PLACEREPLAY_STATISTICS);
    CHECK_EQ_U64(test, work->count, 6);
    for (uint32_t job = 0; job < work->count; job++) {
        CHECK(test, work->answers[job].source.of[COSTBOOK_MEMORY] != COSTBOOK_FROM_KIND);
        if (work->laid[job].kind != 0) seen += work->answers[job].source.of[COSTBOOK_MEMORY] == COSTBOOK_FROM_CLASS ? 1u : 0u;
    }
    CHECK_EQ_U64(test, seen, 2);
}

static void t_copies_are_moved_inside_the_day_and_sorted(ctest_t *test) {
    const placereplay *work = kit_work();
    uint32_t moved = 0;
    CHECK(test, placereplay_lay(kit_work(), kit_invented_day(3, 1), 1));
    CHECK_EQ_U64(test, work->count % 3u, 0);
    for (uint32_t job = 0; job < work->count; job++) {
        const placereplay_laid *laid = &work->laid[job];
        uint64_t recorded_ms = work->input->jobs->rows[laid->row].asked_ms;
        CHECK(test, job == 0 || laid->asked_ms >= work->laid[job - 1u].asked_ms);
        CHECK(test, laid->asked_ms >= 1000 && laid->asked_ms <= work->input->jobs->rows[work->input->jobs->count - 1u].asked_ms);
        if (laid->number < work->count / 3u) CHECK_EQ_U64(test, laid->asked_ms, recorded_ms);
        moved += laid->asked_ms != recorded_ms ? 1u : 0u;
    }
    CHECK(test, moved > work->count / 2u);
}

static void t_times_are_replayed_at_the_reference_speed(ctest_t *test) {
    run(test, kit_play_input("0\t7\ttest\teast\texit\t1001\t3000\t\t\t\t\t\n", 1, 1), PLACEREPLAY_ALL_TRUE);
    CHECK_EQ_U64(test, kit_work()->jobs[0].truth.run_ms, 701);
    CHECK_EQ_U64(test, kit_work()->jobs[0].truth.processor_ms, 2100);
}

static void t_with_true_memory_and_disk_space_no_job_is_stopped(ctest_t *test) {
    const placereplay_input *day = kit_invented_day(3, 1);
    run(test, day, PLACEREPLAY_STATISTICS);
    CHECK(test, kit_work()->sim.result.stopped > 0);
    run(test, day, PLACEREPLAY_TRUE_SPACE);
    CHECK_EQ_U64(test, kit_work()->sim.result.stopped, 0);
    CHECK_EQ_U64(test, kit_work()->sim.result.ended, kit_work()->count);
    run(test, day, PLACEREPLAY_ALL_TRUE);
    CHECK_EQ_U64(test, kit_work()->sim.result.stopped, 0);
}

static const char jobs_with_all_figures[] =
    "0\t7\ttest\tnorth\texit\t1000\t1000\t700000\t50000\t64\t9000\t700\n"
    "5000\t8\ttest\tnorth\texit\t2000\t2000\t800000\t90000\t32\t3000\t800\n";

static void t_with_true_disk_space_no_job_is_stopped_for_it(ctest_t *test) {
    const placereplay_input *input = kit_play_input(jobs_with_all_figures, 1, 1);
    static const uint32_t true_kib[] = {50000, 90000};
    run(test, input, PLACEREPLAY_FIXED);
    CHECK(test, kit_work()->answers[0].allowed_space_kib != DEMAND_UNKNOWN);
    run(test, input, PLACEREPLAY_TRUE_SPACE);
    CHECK_EQ_U64(test, kit_work()->sim.result.stopped, 0);
    CHECK_EQ_U64(test, kit_work()->sim.result.ended, 2);
    for (uint32_t job = 0; job < 2; job++) {
        CHECK_EQ_U64(test, kit_work()->answers[job].value.space_kib, true_kib[job]);
        CHECK_EQ_U64(test, kit_work()->answers[job].value.safe_space_kib, true_kib[job]);
    }
    CHECK_EQ_U64(test, kit_work()->answers[0].value.disk_kib, DEMAND_UNKNOWN);
}

static void t_all_true_takes_every_recorded_figure(ctest_t *test) {
    static const demand wanted = {1000, 1000, 700000, 50000, 64, 9000, 700, 700000, 50000};
    run(test, kit_play_input(jobs_with_all_figures, 1, 1), PLACEREPLAY_ALL_TRUE);
    CHECK_EQ_MEM(test, &kit_work()->answers[0].value, sizeof wanted, &wanted, sizeof wanted);
    CHECK_EQ_U64(test, kit_work()->sim.result.stopped, 0);
}

static void t_a_full_table_loses_its_longest_unused_rows_and_counts_them(ctest_t *test) {
    const placereplay *work = kit_work();
    const placereplay_input *input = kit_many_kinds(MANY_JOBS);
    uint32_t in_use = 0;
    for (uint32_t again = 0; again < 2; again++) {
        run(test, input, PLACEREPLAY_STATISTICS);
        CHECK_EQ_U64(test, g_total.figures[PUSHED_OUT], ROWS_OF_MANY - PLACEREPLAY_ROWS);
        CHECK_EQ_U64(test, work->sim.result.longest_wait_ms, 0);
    }
    for (uint32_t job = 0; job < work->count; job++) {
        if (work->laid[job].kind != KIT_KIND_IN_USE) continue;
        CHECK_EQ_U64(test, work->answers[job].source.of[COSTBOOK_RUN], in_use == 0 ? COSTBOOK_FROM_CLASS : COSTBOOK_FROM_KIND);
        in_use++;
    }
    CHECK_EQ_U64(test, in_use, MANY_JOBS / KIT_KIND_EVERY);
}

static void t_a_job_without_memory_teaches_nothing_and_has_no_truth(ctest_t *test) {
    static const char rows[] =
        "0\t7\ttest\tnorth\tmemory\t1000\t1000\t3999999\t\t\t\t\n"
        "5000\t7\ttest\tnorth\texit\t1000\t2000\t\t\t\t\t9\n";
    static const char wanted[] =
        "job\tkind\tclass\tmachine\tforecast\tallowed_memory_kib\tallowed_space_kib\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\t"
        "disk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\trun_ms_from\tprocessor_ms_from\tmemory_kib_from\t"
        "space_kib_from\tdisk_operations_from\tdisk_kib_from\tnetwork_kib_from\tsafe_memory_kib_from\tsafe_space_kib_from\ttrue_run_ms\t"
        "true_processor_ms\ttrue_memory_kib\ttrue_space_kib\ttrue_disk_operations\ttrue_disk_kib\ttrue_network_kib\n"
        "1\t7\ttest\tnorth\t0\t\t\t20000\t40000\t300000\t10000\t\t\t\t600000\t20000\t"
        "first\tfirst\tfirst\tfirst\tnothing\tnothing\tnothing\tfirst\tfirst\t1000\t1000\t\t\t\t\t\n"
        "2\t7\ttest\tnorth\t0\t\t\t1000\t1000\t300000\t10000\t\t\t\t600000\t20000\t"
        "kind\tkind\tfirst\tfirst\tnothing\tnothing\tnothing\tfirst\tfirst\t1000\t2000\t\t\t\t\t9\n";
    static kit_written table;
    placereplay_out out = kit_out(&table);
    placereplay_out decisions = kit_out(&g_written);
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_play_input(rows, 1, 1), &out, &decisions), PLACEREPLAY_OK);
    CHECK_EQ_STR(test, g_written.text, wanted);
}

static void t_a_stopped_job_has_a_line_with_its_row_for_each_try(ctest_t *test) {
    static const char rows[] =
        "0\t7\ttest\tnorth\texit\t\t1000\t700000\t\t\t\t\n"
        "0\t7\ttest\tnorth\texit\t1000\t1000\t700000\t\t\t\t\n";
    static kit_written table;
    placereplay_out out = kit_out(&table);
    placereplay_out decisions = kit_out(&g_written);
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_play_input(rows, 1, 1), &out, &decisions), PLACEREPLAY_OK);
    CHECK(test, strstr(g_written.text, "\n2\t7\ttest\tnorth\t0\t\t\t20000\t40000\t300000\t10000\t\t\t\t600000\t") != NULL);
    CHECK(test, strstr(g_written.text, "\n2\t7\ttest\tnorth\t0\t600000\t\t20000\t40000\t300000\t10000\t\t\t\t1200000\t") != NULL);
    CHECK(test, strstr(g_written.text, "\tstop\tfirst\t1000\t1000\t700000\t") != NULL);
}

CTEST_SUITE("placereplay_guess",
            {"the_first_job_of_a_kind_gets_the_value_of_its_class", t_the_first_job_of_a_kind_gets_the_value_of_its_class},
            {"a_fixed_prognosis_learns_nothing", t_a_fixed_prognosis_learns_nothing},
            {"only_a_first_value_of_the_processor_time_is_a_guess", t_only_a_first_value_of_the_processor_time_is_a_guess},
            {"learnt_work_beside_assumed_memory_is_no_guess", t_learnt_work_beside_assumed_memory_is_no_guess},
            {"a_class_without_a_first_value_is_a_guess_too", t_a_class_without_a_first_value_is_a_guess_too},
            {"a_true_prognosis_takes_only_what_it_names", t_a_true_prognosis_takes_only_what_it_names},
            {"a_copy_does_not_teach_another_copy", t_a_copy_does_not_teach_another_copy},
            {"copies_are_moved_inside_the_day_and_sorted", t_copies_are_moved_inside_the_day_and_sorted},
            {"times_are_replayed_at_the_reference_speed", t_times_are_replayed_at_the_reference_speed},
            {"with_true_memory_and_disk_space_no_job_is_stopped", t_with_true_memory_and_disk_space_no_job_is_stopped},
            {"with_true_disk_space_no_job_is_stopped_for_it", t_with_true_disk_space_no_job_is_stopped_for_it},
            {"all_true_takes_every_recorded_figure", t_all_true_takes_every_recorded_figure},
            {"a_full_table_loses_its_longest_unused_rows_and_counts_them", t_a_full_table_loses_its_longest_unused_rows_and_counts_them},
            {"a_job_without_memory_teaches_nothing_and_has_no_truth", t_a_job_without_memory_teaches_nothing_and_has_no_truth},
            {"a_stopped_job_has_a_line_with_its_row_for_each_try", t_a_stopped_job_has_a_line_with_its_row_for_each_try})
