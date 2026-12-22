#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/harvest_rows/harvest_rows.h"
#include "systems/factory_work/run/run_result/tests/result_bench.h"
#include "systems/factory_work/run/steps/steps.h"

static const char added[] = "diff --git a/a.txt b/a.txt\n"
                            "new file mode 100644\n"
                            "index 0000000000000000000000000000000000000000..e965047ad7c57865823c7d992b1d046ea66edf78\n"
                            "--- /dev/null\n"
                            "+++ b/a.txt\n"
                            "@@ -0,0 +1 @@\n"
                            "+Hello\n";
static const char report_text[] = "{\"checks\":[]}";
static char rows[PATCH_ROWS_BYTES];
static char big[RUN_RESULT_PATCH_MAX + 1];

static void start(ctest_t *test) {
    CHECK(test, result_bench_open());
    CHECK_EQ_U64(test, result_bench_ended(7), EVTEST_OK);
}

static void harvest_ends(ctest_t *test) {
    CHECK_EQ_U64(test, result_bench_exit(7, 0, false), EVTEST_OK);
}

static void scan_says(ctest_t *test, int32_t code) {
    CHECK_EQ_U64(test, result_bench_scanned(7, code), EVTEST_OK);
}

static void t_an_ended_run_is_harvested(ctest_t *test) {
    run_wanted want;
    char tail[RUN_RESULT_TAIL_MAX];
    const char words[] = "docker-harvesthooks7\0007\0007\0007";
    start(test);
    CHECK_EQ_U64(test, RUN_RESULT_IDS, HARVEST_ROWS_IDS);
    CHECK(test, result_bench_wanted(&want, tail, sizeof tail));
    CHECK_EQ_U64(test, want.run_id, steps_id(7, STEPS_HARVEST));
    CHECK_EQ_U64(test, want.task_id, RESULT_BENCH_TASK);
    CHECK_EQ_U64(test, want.arg_count, RUN_RESULT_IDS);
    CHECK_EQ_U64(test, want.wall_limit_ms, RUN_RESULT_WALL_MS);
    CHECK_EQ_MEM(test, tail, (size_t)want.program_bytes + want.cwd_bytes + want.args_bytes, words, sizeof words);
    CHECK_EQ_U64(test, result_bench_ended(7), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
}

static void t_a_fifth_run_is_refused(ctest_t *test) {
    run_patch_failed failed;
    start(test);
    for (uint64_t run = 8; run < 11; run++) CHECK_EQ_U64(test, result_bench_ended(run), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_ended(11), EVTEST_OK);
    CHECK(test, result_bench_failed(&failed));
    CHECK_EQ_U64(test, failed.run_id, 11u);
    CHECK_EQ_U64(test, failed.reason, RUN_RESULT_WHY_FULL);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
}

static void t_a_good_patch_is_ready_with_its_report(ctest_t *test) {
    run_patch_ready ready;
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, sizeof added - 1u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDERR, 0, report_text, sizeof report_text - 1u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_exit(7, 0, false), EVTEST_OK);
    scan_says(test, 0);
    CHECK(test, result_bench_ready(&ready, rows, sizeof rows));
    CHECK_EQ_U64(test, ready.verdict, RUN_PATCH_GOOD);
    CHECK_EQ_U64(test, ready.files, 1u);
    CHECK_EQ_U64(test, ready.added, 1u);
    CHECK_EQ_U64(test, ready.bytes, sizeof added - 1u);
    CHECK_EQ_U64(test, ready.has_report, 1u);
    CHECK_EQ_MEM(test, rows, ready.rows_bytes, "A 1 0 a.txt\n", 12u);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_FREE);
}

static void harvest_with_report(ctest_t *test, const char *bytes, size_t len) {
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, sizeof added - 1u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDERR, 0, bytes, len}), EVTEST_OK);
    harvest_ends(test);
    scan_says(test, 0);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_READY), 1u);
}

static void t_the_answers_are_told_when_the_run_is_ready(ctest_t *test) {
    static const char answers[] = "{\"done_when\":[{\"answer\":\"met\"},{\"answer\":\"met\"},{\"answer\":\"not met\"},{}]}";
    run_report_read told = {0};
    harvest_with_report(test, answers, sizeof answers - 1u);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_REPORT_READ), 1u);
    CHECK(test, result_bench_answers(&told));
    CHECK_EQ_U64(test, told.run_id, 7u);
    CHECK(test, told.met == 2u && told.not_met == 1u && told.not_checked == 1u);
}

static void t_a_report_without_answers_tells_nothing(ctest_t *test) {
    static const char broken[] = "{\"done_when\":[{\"answer\":\"met\"}";
    harvest_with_report(test, report_text, sizeof report_text - 1u);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_REPORT_READ), 0u);
    harvest_with_report(test, broken, sizeof broken - 1u);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_REPORT_READ), 0u);
    harvest_with_report(test, NULL, 10u);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_REPORT_READ), 0u);
}

static void t_many_answers_stop_at_a_byte(ctest_t *test) {
    static const char head[] = "{\"done_when\":[0";
    static char many[sizeof head + 2u * 300u + 2u];
    run_report_read told = {0};
    size_t used = sizeof head - 1u;
    memcpy(many, head, used);
    for (size_t index = 0; index < 300u; index++) {
        many[used++] = ',';
        many[used++] = '0';
    }
    many[used++] = ']';
    many[used++] = '}';
    harvest_with_report(test, many, used);
    CHECK(test, result_bench_answers(&told));
    CHECK(test, told.not_checked == UINT8_MAX && told.met == 0u && told.not_met == 0u);
}

static void t_no_output_and_too_much_output_are_ready_unread(ctest_t *test) {
    run_patch_ready ready;
    start(test);
    CHECK_EQ_U64(test, result_bench_exit(7, 0, false), EVTEST_OK);
    CHECK(test, result_bench_ready(&ready, NULL, 0u));
    CHECK_EQ_U64(test, ready.verdict, RUN_PATCH_EMPTY);
    CHECK_EQ_U64(test, ready.has_report, 0u);
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, big, RUN_RESULT_PATCH_MAX}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 1, big, 1u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_exit(7, 0, false), EVTEST_OK);
    scan_says(test, 0);
    CHECK(test, result_bench_ready(&ready, NULL, 0u));
    CHECK_EQ_U64(test, ready.verdict, RUN_PATCH_TOO_LARGE);
    CHECK_EQ_U64(test, ready.bytes, RUN_RESULT_PATCH_MAX + 1u);
}

static void t_a_cut_harvest_has_no_patch_and_no_report(ctest_t *test) {
    static const uint8_t none[RUN_RESULT_HASH_BYTES];
    run_patch_ready ready;
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, sizeof added - 1u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDERR, 0, report_text, sizeof report_text - 1u}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_exit(7, 0, true), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, result_bench_ready(&ready, NULL, 0u));
    CHECK_EQ_U64(test, ready.verdict, RUN_PATCH_TOO_LARGE);
    CHECK_EQ_U64(test, ready.has_report, 0u);
    CHECK_EQ_MEM(test, ready.report, sizeof ready.report, none, sizeof none);
    CHECK_EQ_MEM(test, ready.patch, sizeof ready.patch, none, sizeof none);
}

static void t_split_output_a_lost_blob_and_a_bad_exit_fail(ctest_t *test) {
    run_patch_failed failed;
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, 10u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 1, added, 10u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_exit(7, 0, false), EVTEST_OK);
    CHECK(test, result_bench_failed(&failed));
    CHECK_EQ_U64(test, failed.reason, RUN_RESULT_WHY_OUTPUT);
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, sizeof added - 1u}), EVTEST_OK);
    harvest_ends(test);
    result_bench_forget();
    scan_says(test, 0);
    CHECK(test, result_bench_failed(&failed));
    CHECK_EQ_U64(test, failed.reason, RUN_RESULT_WHY_STORE);
    start(test);
    CHECK_EQ_U64(test, result_bench_exit(7, 70, false), EVTEST_OK);
    CHECK(test, result_bench_failed(&failed));
    CHECK_EQ_U64(test, failed.reason, RUN_RESULT_WHY_EXIT);
}

static void t_every_other_end_fails_the_harvest(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_PROC_START_REFUSED,
                                     RUN_REFUSED, RUN_LOST};
    static const uint8_t why[] = {6, 6, 6, 4, 4, 6};
    run_patch_failed failed;
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        start(test);
        CHECK_EQ_U64(test, result_bench_end(kinds[index], 7), EVTEST_OK);
        CHECK(test, result_bench_failed(&failed));
        CHECK_EQ_U64(test, failed.run_id, 7u);
        CHECK_EQ_U64(test, failed.reason, why[index]);
        CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_FREE);
    }
}

static void t_a_patch_waits_for_the_scan_of_the_key(ctest_t *test) {
    run_wanted want;
    char tail[RUN_RESULT_TAIL_MAX];
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, sizeof added - 1u}), EVTEST_OK);
    harvest_ends(test);
    CHECK(test, result_bench_wanted(&want, tail, sizeof tail));
    CHECK_EQ_U64(test, want.run_id, steps_id(7, STEPS_SCAN));
    CHECK_EQ_U64(test, want.arg_count, RUN_RESULT_SCAN_ARGS);
    CHECK_EQ_MEM(test, tail, 17u, "factory-scanhooks", 17u);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_READY), 0u);
}

static void t_a_found_key_or_an_unchecked_patch_is_never_ready(ctest_t *test) {
    static const int32_t codes[] = {1, 2, 3};
    static const uint8_t why[] = {RUN_RESULT_WHY_SECRET, RUN_RESULT_WHY_UNCHECKED, RUN_RESULT_WHY_UNCHECKED};
    run_patch_failed failed;
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        start(test);
        CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, 10u}), EVTEST_OK);
        harvest_ends(test);
        scan_says(test, codes[index]);
        CHECK(test, result_bench_failed(&failed));
        CHECK_EQ_U64(test, failed.reason, why[index]);
        CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_READY), 0u);
        CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_FREE);
    }
}

CTEST_SUITE("run_result",
            {"a_patch_waits_for_the_scan_of_the_key", t_a_patch_waits_for_the_scan_of_the_key},
            {"a_found_key_or_an_unchecked_patch_is_never_ready", t_a_found_key_or_an_unchecked_patch_is_never_ready},
            {"an_ended_run_is_harvested", t_an_ended_run_is_harvested},
            {"a_fifth_run_is_refused", t_a_fifth_run_is_refused},
            {"a_good_patch_is_ready_with_its_report", t_a_good_patch_is_ready_with_its_report},
            {"the_answers_are_told_when_the_run_is_ready", t_the_answers_are_told_when_the_run_is_ready},
            {"a_report_without_answers_tells_nothing", t_a_report_without_answers_tells_nothing},
            {"many_answers_stop_at_a_byte", t_many_answers_stop_at_a_byte},
            {"no_output_and_too_much_output_are_ready_unread", t_no_output_and_too_much_output_are_ready_unread},
            {"a_cut_harvest_has_no_patch_and_no_report", t_a_cut_harvest_has_no_patch_and_no_report},
            {"split_output_a_lost_blob_and_a_bad_exit_fail", t_split_output_a_lost_blob_and_a_bad_exit_fail},
            {"every_other_end_fails_the_harvest", t_every_other_end_fails_the_harvest})
