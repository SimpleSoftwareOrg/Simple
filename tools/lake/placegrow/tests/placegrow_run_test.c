#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/placegrow/src/placegrow_internal.h"
#include "tools/lake/placegrow/tests/placegrow_kit.h"

static placegrow_kit_out first_out;
static placegrow_kit_out second_out;

static const char idle_machines[] =
    "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
    "solo\t4000\t1000\t2000000\t9000000\t\t\t0\n";

static const char idle_classes[] =
    "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\n"
    "job\t10000\t10000\t1500000\t10000\t\t\t\t1500000\t20000\n";

static const char idle_jobs[] =
    "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n"
    "0\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "11000\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "22000\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "33000\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n";

static const char mem_machines[] =
    "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
    "tiny\t16000\t1000\t2000000\t9000000\t\t\t0\n";

static const char mem_jobs[] =
    "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n"
    "0\t1\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "0\t2\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "0\t3\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "0\t4\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "0\t5\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "0\t6\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "0\t7\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
    "0\t8\tjob\ttiny\texit\t10000\t10000\t1500000\t10000\t\t\t\n";

static const char mem_choices[] =
    "choice\tchange\tvalue\n"
    "more_memory\tmemory\ttiny\t4\n"
    "more_processors\tprocessors\ttiny\t4\n";

static const char second_machine_choice[] =
    "choice\tchange\tvalue\n"
    "second_box\tadd\tduo\t4000\t1000\t2000000\t9000000\t\t\t0\n";

typedef struct run_spec {
    const char *machines;
    const char *classes;
    const char *jobs;
    const char *choices_text;
    uint32_t seeds;
    placegrow_kit_out *buffer;
} run_spec;

static void run_case(ctest_t *test, const run_spec *spec) {
    placereplay_input *input = placegrow_kit_load(spec->machines, spec->classes, spec->jobs, spec->seeds);
    placegrow_choices *choices = placegrow_kit_choices();
    placereplay_out out = placegrow_kit_writer(spec->buffer);
    CHECK_EQ_U64(test, placegrow_read_choices(core_str_from_cstr(spec->choices_text), input->machines, choices), 0);
    CHECK_EQ_U64(test, placegrow_run(placegrow_kit_work(), input, choices, &out), PLACEGROW_OK);
}

static void t_a_second_machine_on_an_idle_farm_brings_nothing(ctest_t *test) {
    run_spec spec = {idle_machines, idle_classes, idle_jobs, second_machine_choice, 2, &first_out};
    placegrow_verdict verdict;
    const placegrow_row *overfull;
    int64_t overfull_gain;
    run_case(test, &spec);
    CHECK(test, placegrow_kit_find_verdict(placegrow_kit_choices(), placegrow_kit_work(), "second_box", &verdict));
    CHECK(test, verdict.brings_nothing);
    CHECK_EQ_I64(test, verdict.gain_percent, 0);
    overfull = placegrow_kit_find_row(placegrow_kit_choices(), placegrow_kit_work(), "second_box", PLACEGROW_LOADS - 1u);
    CHECK(test, overfull != NULL);
    overfull_gain = placegrow_gain_of(overfull);
    CHECK(test, overfull_gain >= PLACEGROW_BIG_PERCENT);
    CHECK(test, strstr(first_out.text, "\nsecond_box\tbrings nothing\t") != NULL);
}

static void t_more_memory_helps_when_memory_is_what_is_short(ctest_t *test) {
    run_spec spec = {mem_machines, idle_classes, mem_jobs, mem_choices, 1, &first_out};
    placegrow_verdict verdict;
    run_case(test, &spec);
    CHECK(test, placegrow_kit_find_verdict(placegrow_kit_choices(), placegrow_kit_work(), "more_memory", &verdict));
    CHECK(test, !verdict.brings_nothing);
    CHECK(test, verdict.gain_percent >= PLACEGROW_BIG_PERCENT);
    CHECK_EQ_U64(test, verdict.first_twenty_load, 1);
    CHECK(test, strstr(first_out.text, "\nmore_memory\tbrings nothing\t") == NULL);
    CHECK(test, strstr(first_out.text, "%\t1\n") != NULL);
}

static void t_more_processors_do_not_help_then(ctest_t *test) {
    run_spec spec = {mem_machines, idle_classes, mem_jobs, mem_choices, 1, &first_out};
    placegrow_verdict verdict;
    run_case(test, &spec);
    CHECK(test, placegrow_kit_find_verdict(placegrow_kit_choices(), placegrow_kit_work(), "more_processors", &verdict));
    CHECK(test, verdict.brings_nothing);
    CHECK_EQ_I64(test, verdict.gain_percent, 0);
    CHECK_EQ_U64(test, verdict.first_twenty_load, 0);
    CHECK(test, strstr(first_out.text, "\nmore_processors\tbrings nothing\tnone\n") != NULL);
}

static void t_the_same_input_gives_the_same_bytes_twice(ctest_t *test) {
    run_spec first_spec = {mem_machines, idle_classes, mem_jobs, mem_choices, 3, &first_out};
    run_spec second_spec = {mem_machines, idle_classes, mem_jobs, mem_choices, 3, &second_out};
    run_case(test, &first_spec);
    run_case(test, &second_spec);
    CHECK(test, first_out.length > 0);
    CHECK_EQ_MEM(test, first_out.text, first_out.length, second_out.text, second_out.length);
}

static placegrow_row test_base_rows[PLACEGROW_LOADS];
static placegrow_row test_choice_rows[PLACEGROW_LOADS];

static void set_all_rows(uint64_t before_ms, uint64_t after_ms) {
    for (uint32_t index = 0; index < PLACEGROW_LOADS; index++) {
        test_base_rows[index] = (placegrow_row){.ended_sum = 100, .before_sum_ms = before_ms, .after_sum_ms = before_ms};
        test_choice_rows[index] = (placegrow_row){.ended_sum = 100, .before_sum_ms = before_ms, .after_sum_ms = after_ms};
    }
}

static void t_brings_nothing_is_said_at_4_9_and_not_at_5_0(ctest_t *test) {
    placegrow_verdict verdict;
    set_all_rows(1000, 951);
    verdict = placegrow_judge_of(test_base_rows, test_choice_rows);
    CHECK(test, verdict.brings_nothing);
    CHECK_EQ_I64(test, verdict.gain_percent, 4);
    set_all_rows(1000, 950);
    verdict = placegrow_judge_of(test_base_rows, test_choice_rows);
    CHECK(test, !verdict.brings_nothing);
    CHECK_EQ_I64(test, verdict.gain_percent, 5);
    set_all_rows(10000, 9501);
    CHECK(test, placegrow_judge_of(test_base_rows, test_choice_rows).brings_nothing);
    CHECK_EQ_I64(test, placegrow_percent_of(0, 0), 0);
    CHECK_EQ_I64(test, placegrow_percent_of(1000, 1200), -20);
    CHECK_EQ_I64(test, placegrow_percent_of(UINT64_MAX, UINT64_MAX - UINT64_MAX / 20u), 4);
    CHECK_EQ_I64(test, placegrow_percent_of(UINT64_MAX, UINT64_MAX - (UINT64_MAX / 20u + 1u)), 5);
}

static void set_five_rows(const uint64_t values[PLACEGROW_LOADS]) {
    for (uint32_t index = 0; index < PLACEGROW_LOADS; index++) test_choice_rows[index].after_sum_ms = values[index];
}

static void t_first_load_at_twenty_percent(ctest_t *test) {
    static const uint64_t at_three[PLACEGROW_LOADS] = {9500, 8001, 8000, 5000, 4000};
    static const uint64_t never[PLACEGROW_LOADS] = {9900, 9000, 8500, 8100, 8001};
    static const uint64_t at_six[PLACEGROW_LOADS] = {10000, 10000, 10000, 10000, 8000};
    set_all_rows(10000, 10000);
    set_five_rows(at_three);
    CHECK_EQ_U64(test, placegrow_judge_of(test_base_rows, test_choice_rows).first_twenty_load, 3);
    set_five_rows(never);
    CHECK_EQ_U64(test, placegrow_judge_of(test_base_rows, test_choice_rows).first_twenty_load, 0);
    set_five_rows(at_six);
    CHECK_EQ_U64(test, placegrow_judge_of(test_base_rows, test_choice_rows).first_twenty_load, 6);
}

static void t_output_names_the_direction_disclaimer(ctest_t *test) {
    run_spec spec = {idle_machines, idle_classes, idle_jobs, second_machine_choice, 1, &first_out};
    run_case(test, &spec);
    CHECK(test, strstr(first_out.text, "direction, not a forecast in seconds") != NULL);
    CHECK(test, strstr(first_out.text, "small gain") == NULL);
}

static void t_short_mean_counts_only_short_jobs(ctest_t *test) {
    static const char mixed_classes[] =
        "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\n"
        "job\t10000\t10000\t500000\t10000\t\t\t\t500000\t20000\n";
    static const char mixed_jobs[] =
        "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n"
        "0\t1\tjob\tsolo\texit\t10000\t10000\t500000\t10000\t\t\t\n"
        "20000\t2\tjob\tsolo\texit\t100000\t100000\t500000\t10000\t\t\t\n";
    static const char empty_choices[] = "choice\tchange\tvalue\n";
    run_spec spec = {idle_machines, mixed_classes, mixed_jobs, empty_choices, 1, &first_out};
    run_case(test, &spec);
    CHECK_EQ_U64(test, placegrow_kit_work()->today[0].short_mean_ms, 10000);
    CHECK_EQ_U64(test, placegrow_kit_work()->today[0].mean_ms, 55000);
}

static void t_request_limit_and_write_errors(ctest_t *test) {
    char *good[] = {"placegrow", "m", "c", "j", "8", "ch"};
    char *most[] = {"placegrow", "m", "c", "j", "1000", "ch"};
    char *bad_zero[] = {"placegrow", "m", "c", "j", "0", "ch"};
    char *bad_high[] = {"placegrow", "m", "c", "j", "1001", "ch"};
    char *bad_lead[] = {"placegrow", "m", "c", "j", "01", "ch"};
    placegrow_request request;
    placereplay_input *input;
    placegrow_choices *choices = placegrow_kit_choices();
    placereplay_out out = placegrow_kit_writer(&first_out);
    CHECK(test, placegrow_request_of(6, good, &request));
    CHECK_EQ_U64(test, request.seeds, 8);
    CHECK(test, placegrow_request_of(6, most, &request));
    CHECK_EQ_U64(test, request.seeds, PLACEREPLAY_MOST);
    CHECK(test, !placegrow_request_of(5, good, &request));
    CHECK(test, !placegrow_request_of(7, good, &request));
    CHECK(test, !placegrow_request_of(6, bad_zero, &request));
    CHECK(test, !placegrow_request_of(6, bad_high, &request));
    CHECK(test, !placegrow_request_of(6, bad_lead, &request));
    input = placegrow_kit_load(idle_machines, idle_classes, idle_jobs, 1);
    CHECK_EQ_U64(test, placegrow_read_choices(core_str_from_cstr(second_machine_choice), input->machines, choices), 0);
    first_out.limit = 20;
    CHECK_EQ_U64(test, placegrow_run(placegrow_kit_work(), input, choices, &out), PLACEGROW_E_WRITE);
    input->seeds = 0;
    CHECK_EQ_U64(test, placegrow_run(placegrow_kit_work(), input, choices, &out), PLACEGROW_E_LIMIT);
    input->seeds = PLACEREPLAY_MOST + 1u;
    CHECK_EQ_U64(test, placegrow_run(placegrow_kit_work(), input, choices, &out), PLACEGROW_E_LIMIT);
}

static void t_percent_of_clamps_huge_slowdowns(ctest_t *test) {
    uint64_t edge = (uint64_t)INT64_MAX / 100u;
    CHECK_EQ_I64(test, placegrow_percent_of(1, 184467440737095517ULL), -INT64_MAX);
    CHECK_EQ_I64(test, placegrow_percent_of(1, 184467440737095518ULL), -INT64_MAX);
    CHECK_EQ_I64(test, placegrow_percent_of(2, 368934881474191036ULL), -INT64_MAX);
    CHECK_EQ_I64(test, placegrow_percent_of(10, 1844674407370955170ULL), -INT64_MAX);
    CHECK_EQ_I64(test, placegrow_percent_of(1, UINT64_MAX), -INT64_MAX);
    CHECK_EQ_I64(test, placegrow_percent_of(1, edge + 1u), -(int64_t)(edge * 100u));
    CHECK_EQ_I64(test, placegrow_percent_of(1, edge + 2u), -INT64_MAX);
    CHECK_EQ_I64(test, placegrow_percent_of(100, (uint64_t)INT64_MAX + 100u), -INT64_MAX);
}

static placegrow_sum test_sum;
static placegrow_sample test_sample;
static placegrow_row test_row;

static void add_value(placegrow_figure figure, uint64_t value, uint32_t seeds) {
    memset(&test_sample, 0, sizeof test_sample);
    test_sample.figures[figure] = value;
    placegrow_sum_add(&test_sum, &test_sample, seeds);
}

static void finish_repeated(placegrow_figure figure, uint64_t value, uint32_t repeats, uint32_t seeds) {
    memset(&test_sum, 0, sizeof test_sum);
    for (uint32_t step = 0; step < repeats; step++) add_value(figure, value, seeds);
    placegrow_sum_finish(&test_sum, seeds, &test_row);
}

static void t_multi_seed_accumulation_rounds_up_without_overflow(ctest_t *test) {
    finish_repeated(PLACEGROW_STOPPED, 1, 1, 2);
    CHECK_EQ_U64(test, test_row.stopped, 1);
    finish_repeated(PLACEGROW_STOPPED, 1, 2, 2);
    CHECK_EQ_U64(test, test_row.stopped, 1);
    finish_repeated(PLACEGROW_STOPPED, 0, 2, 2);
    CHECK_EQ_U64(test, test_row.stopped, 0);
    finish_repeated(PLACEGROW_NOT_ENDED, 1, 1, 1000);
    CHECK_EQ_U64(test, test_row.not_ended, 1);
    finish_repeated(PLACEGROW_MEAN, 1, 2, 2);
    CHECK_EQ_U64(test, test_sum.whole[PLACEGROW_MEAN], 1);
    CHECK_EQ_U64(test, test_sum.rest[PLACEGROW_MEAN], 0);
    finish_repeated(PLACEGROW_LONGEST_WAIT, 20000000000000000ULL, 1000, 1000);
    CHECK_EQ_U64(test, test_row.longest_wait_ms, 20000000000000000ULL);
    finish_repeated(PLACEGROW_LONGEST_WAIT, UINT64_MAX - 10u, 1, 1000);
    CHECK_EQ_U64(test, test_row.longest_wait_ms, 18446744073709552ULL);
    finish_repeated(PLACEGROW_LONGEST_WAIT, UINT64_MAX, 1000, 1000);
    CHECK_EQ_U64(test, test_row.longest_wait_ms, UINT64_MAX);
}

static void t_sums_over_the_seeds_are_exact_or_capped(ctest_t *test) {
    memset(&test_sum, 0, sizeof test_sum);
    add_value(PLACEGROW_AFTER, 1001, 2);
    add_value(PLACEGROW_AFTER, 1000, 2);
    placegrow_sum_finish(&test_sum, 2, &test_row);
    CHECK_EQ_U64(test, test_row.after_sum_ms, 2001);
    finish_repeated(PLACEGROW_BEFORE, 20000000000000000ULL, 1000, 1000);
    CHECK_EQ_U64(test, test_row.before_sum_ms, UINT64_MAX);
    finish_repeated(PLACEGROW_ENDED, 39, 3, 8);
    CHECK_EQ_U64(test, test_row.ended_sum, 117);
}

static const char fit_classes[] =
    "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\n"
    "small\t1000\t1000\t100000\t1000\t\t\t\t200000\t2000\n"
    "large\t50000\t50000\t1000000\t1000\t\t\t\t1500000\t2000\n";

static const char fit_jobs[] =
    "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n"
    "0\t1\tsmall\ttiny\texit\t1000\t1000\t100000\t1000\t\t\t\n"
    "0\t2\tlarge\ttiny\texit\t50000\t50000\t3000000\t1000\t\t\t\n"
    "60000\t1\tsmall\ttiny\texit\t1000\t1000\t100000\t1000\t\t\t\n"
    "60000\t2\tlarge\ttiny\texit\t50000\t50000\t3000000\t1000\t\t\t\n";

static void t_a_choice_that_lets_more_jobs_end_brings_something(ctest_t *test) {
    run_spec spec = {mem_machines, fit_classes, fit_jobs, mem_choices, 3, &first_out};
    placegrow_verdict verdict;
    const placegrow_row *grown;
    run_case(test, &spec);
    CHECK(test, placegrow_kit_find_verdict(placegrow_kit_choices(), placegrow_kit_work(), "more_memory", &verdict));
    CHECK(test, !verdict.brings_nothing);
    CHECK_EQ_I64(test, verdict.more_ended, 2);
    CHECK_EQ_U64(test, verdict.first_twenty_load, 1);
    CHECK_EQ_U64(test, placegrow_kit_work()->today[0].mean_ms, 1000);
    CHECK_EQ_U64(test, placegrow_kit_work()->today[0].not_ended, 2);
    CHECK_EQ_U64(test, placegrow_kit_work()->today[3].not_ended, 8);
    grown = placegrow_kit_find_row(placegrow_kit_choices(), placegrow_kit_work(), "more_memory", 0);
    CHECK(test, grown->mean_ms > 25000);
    CHECK_EQ_U64(test, grown->not_ended, 0);
    CHECK_EQ_I64(test, placegrow_gain_of(grown), 0);
    CHECK(test, strstr(first_out.text, "\nmore_memory\t0%, 2 more jobs end\t1\n") != NULL);
    CHECK(test, strstr(first_out.text, "\nmore_processors\tbrings nothing\tnone\n") != NULL);
}

static void t_the_whole_table_is_written(ctest_t *test) {
    static const char table[] =
        "\nchoice\tcopies\tmean_ms\tninety_ms\tshort_mean_ms\tshort_ninety_ms\tlongest_wait_ms\tstopped\tnot_ended\tgain_percent\n"
        "today\t1\t90\t91\t92\t93\t94\t95\t96\t0\n"
        "today\t2\t90\t91\t92\t93\t94\t95\t96\t0\n"
        "today\t3\t90\t91\t92\t93\t94\t95\t96\t0\n"
        "today\t4\t90\t91\t92\t93\t94\t95\t96\t0\n"
        "today\t6\t90\t91\t92\t93\t94\t95\t96\t0\n"
        "second_box\t1\t80\t81\t82\t83\t84\t85\t86\t-30\n";
    run_spec spec = {idle_machines, idle_classes, idle_jobs, second_machine_choice, 1, &first_out};
    placegrow *work = placegrow_kit_work();
    placereplay_out out;
    run_case(test, &spec);
    for (uint32_t load = 0; load < PLACEGROW_LOADS; load++) work->today[load] = (placegrow_row){90, 91, 92, 93, 94, 95, 96, 4, 10, 10};
    work->rows[0][0] = (placegrow_row){80, 81, 82, 83, 84, 85, 86, 4, 10, 13};
    out = placegrow_kit_writer(&first_out);
    CHECK(test, placegrow_write_report(work, placegrow_kit_load(idle_machines, idle_classes, idle_jobs, 1), placegrow_kit_choices(), &out));
    CHECK(test, strstr(first_out.text, table) != NULL);
}

static void check_verdict_text(ctest_t *test, const placegrow_verdict *verdict, const char *wanted) {
    placereplay_input *input = placegrow_kit_load(idle_machines, idle_classes, idle_jobs, 1);
    placegrow_choices *choices = placegrow_kit_choices();
    placereplay_out out = placegrow_kit_writer(&first_out);
    CHECK_EQ_U64(test, placegrow_read_choices(core_str_from_cstr(second_machine_choice), input->machines, choices), 0);
    placegrow_kit_work()->verdicts[0] = *verdict;
    CHECK(test, placegrow_write_report(placegrow_kit_work(), input, choices, &out));
    CHECK(test, strstr(first_out.text, wanted) != NULL);
}

static void t_a_choice_by_which_fewer_jobs_end_brings_nothing(ctest_t *test) {
    placegrow_verdict verdict;
    set_all_rows(1000, 500);
    CHECK(test, !placegrow_judge_of(test_base_rows, test_choice_rows).brings_nothing);
    for (uint32_t index = 0; index < PLACEGROW_LOADS; index++) test_choice_rows[index].ended_sum = 99;
    verdict = placegrow_judge_of(test_base_rows, test_choice_rows);
    CHECK(test, verdict.brings_nothing);
    CHECK_EQ_I64(test, verdict.more_ended, -1);
    CHECK_EQ_U64(test, verdict.first_twenty_load, 0);
    check_verdict_text(test, &verdict, "\nsecond_box\tbrings nothing, 1 fewer job ends\tnone\n");
}

static void t_twenty_percent_more_ended_jobs_count_as_twenty_percent(ctest_t *test) {
    placegrow_verdict verdict;
    set_all_rows(1000, 1000);
    test_choice_rows[0].ended_sum = 101;
    test_choice_rows[1].ended_sum = 119;
    test_choice_rows[2].ended_sum = 120;
    verdict = placegrow_judge_of(test_base_rows, test_choice_rows);
    CHECK(test, !verdict.brings_nothing);
    CHECK_EQ_I64(test, verdict.more_ended, 1);
    CHECK_EQ_U64(test, verdict.first_twenty_load, 3);
    check_verdict_text(test, &verdict, "\nsecond_box\t0%, 1 more job ends\t3\n");
    test_choice_rows[1].after_sum_ms = 800;
    CHECK_EQ_U64(test, placegrow_judge_of(test_base_rows, test_choice_rows).first_twenty_load, 2);
    set_all_rows(0, 0);
    for (uint32_t index = 0; index < PLACEGROW_LOADS; index++) test_base_rows[index].ended_sum = 0;
    for (uint32_t index = 0; index < PLACEGROW_LOADS; index++) test_choice_rows[index].ended_sum = 0;
    CHECK_EQ_U64(test, placegrow_judge_of(test_base_rows, test_choice_rows).first_twenty_load, 0);
    test_choice_rows[4].ended_sum = 1;
    CHECK_EQ_U64(test, placegrow_judge_of(test_base_rows, test_choice_rows).first_twenty_load, 6);
}

static void t_the_gain_compares_only_jobs_that_end_both_times(ctest_t *test) {
    static uint64_t today_answers[PLACEREPLAY_JOBS];
    placereplay *replay = &placegrow_kit_work()->replay;
    placereplay_total total = {{0}};
    memset(replay, 0, sizeof *replay);
    replay->count = 4;
    for (uint32_t job = 0; job < 4; job++) replay->sim.jobs[job] = (placesim_state){.ended = job != 2, .answer_ms = 100u * (job + 1u)};
    placegrow_keep_answers(replay, today_answers);
    for (uint32_t job = 0; job < 4; job++) replay->sim.jobs[job] = (placesim_state){.ended = job != 0, .answer_ms = 60u * (job + 1u)};
    total.figures[5] = 3;
    test_sample = placegrow_sample_of(replay, &total, today_answers);
    CHECK_EQ_U64(test, test_sample.figures[PLACEGROW_BEFORE], 300);
    CHECK_EQ_U64(test, test_sample.figures[PLACEGROW_AFTER], 180);
    CHECK_EQ_U64(test, test_sample.figures[PLACEGROW_ENDED], 3);
    CHECK_EQ_U64(test, test_sample.figures[PLACEGROW_NOT_ENDED], 1);
    replay->count = 1;
    CHECK_EQ_U64(test, placegrow_sample_of(replay, &total, today_answers).figures[PLACEGROW_BEFORE], 0);
}

static void t_uses_statistics_and_least_loaded(ctest_t *test) {
    static const char empty_choices[] = "choice\tchange\tvalue\n";
    static const char learn_classes[] =
        "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\n"
        "job\t10000\t10000\t500000\t10000\t\t\t\t500000\t20000\n";
    static const char learn_jobs[] =
        "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n"
        "0\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
        "11000\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
        "22000\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
        "33000\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n"
        "33000\t1\tjob\tsolo\texit\t10000\t10000\t1500000\t10000\t\t\t\n";
    static const char pair_machines[] =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "first_box\t4000\t1000\t4000000\t9000000\t\t\t0\n"
        "second_box\t4000\t1000\t4000000\t9000000\t\t\t0\n";
    static const char busy_classes[] =
        "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib\n"
        "busy\t10000\t10000\t1000000\t10000\t\t\t\t1000000\t20000\n";
    static const char busy_jobs[] =
        "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\n"
        "0\t1\tbusy\tfirst_box\texit\t10000\t30000\t1000000\t10000\t\t\t\n"
        "0\t2\tbusy\tfirst_box\texit\t10000\t30000\t1000000\t10000\t\t\t\n";
    run_spec learn_spec = {idle_machines, learn_classes, learn_jobs, empty_choices, 1, &first_out};
    run_spec busy_spec = {pair_machines, busy_classes, busy_jobs, empty_choices, 1, &second_out};
    run_case(test, &learn_spec);
    CHECK_EQ_U64(test, placegrow_kit_work()->today[0].stopped, 3);
    run_case(test, &busy_spec);
    CHECK_EQ_U64(test, placegrow_kit_work()->today[0].mean_ms, 10000);
}

CTEST_SUITE("placegrow_run",
            {"a_second_machine_on_an_idle_farm_brings_nothing", t_a_second_machine_on_an_idle_farm_brings_nothing},
            {"more_memory_helps_when_memory_is_what_is_short", t_more_memory_helps_when_memory_is_what_is_short},
            {"more_processors_do_not_help_then", t_more_processors_do_not_help_then},
            {"the_same_input_gives_the_same_bytes_twice", t_the_same_input_gives_the_same_bytes_twice},
            {"brings_nothing_is_said_at_4_9_and_not_at_5_0", t_brings_nothing_is_said_at_4_9_and_not_at_5_0},
            {"first_load_at_twenty_percent", t_first_load_at_twenty_percent},
            {"output_names_the_direction_disclaimer", t_output_names_the_direction_disclaimer},
            {"short_mean_counts_only_short_jobs", t_short_mean_counts_only_short_jobs},
            {"request_limit_and_write_errors", t_request_limit_and_write_errors},
            {"percent_of_clamps_huge_slowdowns", t_percent_of_clamps_huge_slowdowns},
            {"multi_seed_accumulation_rounds_up_without_overflow", t_multi_seed_accumulation_rounds_up_without_overflow},
            {"sums_over_the_seeds_are_exact_or_capped", t_sums_over_the_seeds_are_exact_or_capped},
            {"a_choice_that_lets_more_jobs_end_brings_something", t_a_choice_that_lets_more_jobs_end_brings_something},
            {"the_whole_table_is_written", t_the_whole_table_is_written},
            {"a_choice_by_which_fewer_jobs_end_brings_nothing", t_a_choice_by_which_fewer_jobs_end_brings_nothing},
            {"twenty_percent_more_ended_jobs_count_as_twenty_percent", t_twenty_percent_more_ended_jobs_count_as_twenty_percent},
            {"the_gain_compares_only_jobs_that_end_both_times", t_the_gain_compares_only_jobs_that_end_both_times},
            {"uses_statistics_and_least_loaded", t_uses_statistics_and_least_loaded})
