#include "ctest/ctest.h"
#include "tools/lake/placereplay/tests/read_kit.h"

static placereplay_machines g_machines;
static placereplay_classes g_classes;
static placereplay_jobs g_jobs;

static void names_are(ctest_t *test, core_str_t name, const char *wanted) {
    CHECK(test, core_str_eq(name, core_str_from_cstr(wanted)));
}

static void t_every_field_of_a_machine(ctest_t *test) {
    static const char rows[] = "north\t10000\t1000\t4000\t9000\t700\t800\t60\nsouth\t24000\t800\t8000\t5000\t\t\t0\n";
    static const demand_claim sizes[] = {{10000, 4000, 9000, 700, 800, 0}, {24000, 8000, 5000, DEMAND_UNKNOWN, DEMAND_UNKNOWN, 0}};
    CHECK_EQ_U64(test, kit_machines(rows, "", &g_machines), 0);
    CHECK_EQ_U64(test, g_machines.count, 2);
    names_are(test, g_machines.rows[0].name, "north");
    names_are(test, g_machines.rows[1].name, "south");
    CHECK_EQ_MEM(test, &g_machines.rows[0].size, sizeof sizes[0], &sizes[0], sizeof sizes[0]);
    CHECK_EQ_MEM(test, &g_machines.rows[1].size, sizeof sizes[1], &sizes[1], sizeof sizes[1]);
    CHECK_EQ_U64(test, g_machines.rows[0].speed_milli, 1000);
    CHECK_EQ_U64(test, g_machines.rows[1].speed_milli, 800);
    CHECK_EQ_U64(test, g_machines.rows[0].held_s, 60);
    CHECK_EQ_U64(test, g_machines.rows[1].held_s, 0);
}

static void t_every_field_of_a_class(ctest_t *test) {
    static const char rows[] = "build\t1\t2\t3\t4\t5\t6\t7\t8\t9\ntest\t\t\t30\t40\t\t\t\t80\t90\n";
    static const demand first[] = {{1, 2, 3, 4, 5, 6, 7, 8, 9},
                                   {DEMAND_UNKNOWN, DEMAND_UNKNOWN, 30, 40, DEMAND_UNKNOWN, DEMAND_UNKNOWN, DEMAND_UNKNOWN, 80, 90}};
    CHECK_EQ_U64(test, kit_classes(rows, "", &g_classes), 0);
    CHECK_EQ_U64(test, g_classes.count, 2);
    names_are(test, g_classes.rows[0].name, "build");
    names_are(test, g_classes.rows[1].name, "test");
    CHECK_EQ_MEM(test, &g_classes.rows[0].first, sizeof first[0], &first[0], sizeof first[0]);
    CHECK_EQ_MEM(test, &g_classes.rows[1].first, sizeof first[1], &first[1], sizeof first[1]);
}

static void job_is(ctest_t *test, const placereplay_job *job, const placereplay_job *wanted) {
    CHECK_EQ_U64(test, job->asked_ms, wanted->asked_ms);
    CHECK_EQ_U64(test, job->kind, wanted->kind);
    CHECK_EQ_U64(test, job->job_class, wanted->job_class);
    CHECK_EQ_U64(test, job->machine, wanted->machine);
    CHECK_EQ_U64(test, job->end, wanted->end);
    CHECK_EQ_MEM(test, &job->used, sizeof job->used, &wanted->used, sizeof wanted->used);
}

static void t_every_field_of_a_job(ctest_t *test) {
    static const char rows[] =
        "1000\t18446744073709551615\tbuild\tsouth\texit\t1\t2\t3\t4\t5\t6\t7\n"
        "1000\t\ttest\tnorth\texit\t10\t20\t\t40\t\t\t\n";
    static const placereplay_job wanted[] = {
        {1000, UINT64_MAX, 0, 1, PLACEREPLAY_EXIT, {1, 2, 3, 4, 5, 6, 7, DEMAND_UNKNOWN, DEMAND_UNKNOWN}},
        {1000,
         0,
         1,
         0,
         PLACEREPLAY_EXIT,
         {10, 20, DEMAND_UNKNOWN, 40, DEMAND_UNKNOWN, DEMAND_UNKNOWN, DEMAND_UNKNOWN, DEMAND_UNKNOWN, DEMAND_UNKNOWN}}};
    static const uint32_t known[COSTBOOK_FIGURES] = {2, 2, 1, 2, 1, 1, 1};
    CHECK_EQ_U64(test, kit_jobs(rows, "", &g_jobs), 0);
    CHECK_EQ_U64(test, g_jobs.count, 2);
    job_is(test, &g_jobs.rows[0], &wanted[0]);
    job_is(test, &g_jobs.rows[1], &wanted[1]);
    CHECK_EQ_MEM(test, g_jobs.known, sizeof g_jobs.known, known, sizeof known);
}

static void t_an_empty_figure_is_unknown_and_not_zero(ctest_t *test) {
    CHECK_EQ_U64(test, kit_jobs("0\t\ttest\tnorth\texit\t\t0\t\t\t\t\t\n", "", &g_jobs), 0);
    CHECK_EQ_U64(test, g_jobs.rows[0].used.run_ms, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, g_jobs.rows[0].used.memory_kib, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, g_jobs.known[COSTBOOK_RUN], 0);
    CHECK_EQ_U64(test, g_jobs.rows[0].used.processor_ms, 0);
    CHECK_EQ_U64(test, g_jobs.known[COSTBOOK_PROCESSOR], 1);
}

static void stopped_job(ctest_t *test, const char *row, const demand *wanted) {
    CHECK_EQ_U64(test, kit_jobs(row, "", &g_jobs), 0);
    CHECK_EQ_MEM(test, &g_jobs.rows[0].used, sizeof *wanted, wanted, sizeof *wanted);
}

static void t_a_job_stopped_for_memory_has_no_known_memory(ctest_t *test) {
    static const demand wanted = {1, 2, DEMAND_UNKNOWN, 4, 5, 6, 7, DEMAND_UNKNOWN, DEMAND_UNKNOWN};
    stopped_job(test, "0\t\ttest\tnorth\tmemory\t1\t2\t3\t4\t5\t6\t7\n", &wanted);
    CHECK_EQ_U64(test, g_jobs.known[COSTBOOK_MEMORY], 0);
    CHECK_EQ_U64(test, g_jobs.known[COSTBOOK_SPACE], 1);
}

static void t_a_job_stopped_for_disk_space_has_no_known_disk_space(ctest_t *test) {
    static const demand wanted = {1, 2, 3, DEMAND_UNKNOWN, 5, 6, 7, DEMAND_UNKNOWN, DEMAND_UNKNOWN};
    stopped_job(test, "0\t\ttest\tnorth\tdisk\t1\t2\t3\t4\t5\t6\t7\n", &wanted);
    CHECK_EQ_U64(test, g_jobs.known[COSTBOOK_SPACE], 0);
}

static void t_a_job_stopped_by_the_clock_has_no_known_run_time(ctest_t *test) {
    static const demand wanted = {DEMAND_UNKNOWN, 2, 3, 4, 5, 6, 7, DEMAND_UNKNOWN, DEMAND_UNKNOWN};
    stopped_job(test, "0\t\ttest\tnorth\twall\t1\t2\t3\t4\t5\t6\t7\n", &wanted);
    CHECK_EQ_U64(test, g_jobs.known[COSTBOOK_RUN], 0);
}

static void t_a_header_alone_is_an_empty_file(ctest_t *test) {
    CHECK_EQ_U64(test, kit_machines("", "", &g_machines), 0);
    CHECK_EQ_U64(test, kit_classes("", "", &g_classes), 0);
    CHECK_EQ_U64(test, kit_jobs("", "", &g_jobs), 0);
    CHECK_EQ_U64(test, (uint64_t)g_machines.count + g_classes.count + g_jobs.count, 0);
}

CTEST_SUITE("placereplay_read",
            {"every_field_of_a_machine", t_every_field_of_a_machine},
            {"every_field_of_a_class", t_every_field_of_a_class},
            {"every_field_of_a_job", t_every_field_of_a_job},
            {"an_empty_figure_is_unknown_and_not_zero", t_an_empty_figure_is_unknown_and_not_zero},
            {"a_job_stopped_for_memory_has_no_known_memory", t_a_job_stopped_for_memory_has_no_known_memory},
            {"a_job_stopped_for_disk_space_has_no_known_disk_space", t_a_job_stopped_for_disk_space_has_no_known_disk_space},
            {"a_job_stopped_by_the_clock_has_no_known_run_time", t_a_job_stopped_by_the_clock_has_no_known_run_time},
            {"a_header_alone_is_an_empty_file", t_a_header_alone_is_an_empty_file})
