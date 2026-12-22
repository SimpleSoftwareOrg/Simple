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
static run_patch_ready held;
static char first_words[RUN_RESULT_TAIL_MAX];
static char now_words[RUN_RESULT_TAIL_MAX];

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
    CHECK_EQ_U64(test, result_bench_cut_short(11, RUN_AGENT_CAUSE_EXIT), EVTEST_OK);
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
    static const uint16_t kinds[] = {RUN_PROC_START_REFUSED, RUN_REFUSED};
    static const uint8_t why[] = {4, 4};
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

static void end_says(ctest_t *test, uint16_t kind) {
    CHECK_EQ_U64(test, result_bench_end(kind, 7), EVTEST_OK);
}

static void wanted_is(ctest_t *test, uint8_t field, const char *words, size_t len) {
    run_wanted want = {0};
    CHECK(test, result_bench_wanted(&want, now_words, sizeof now_words));
    CHECK_EQ_U64(test, want.run_id, steps_id(7, field));
    CHECK_EQ_MEM(test, now_words, (size_t)want.program_bytes + want.cwd_bytes + want.args_bytes, words, len);
}

static void failed_is(ctest_t *test, uint8_t why) {
    run_patch_failed failed = {0};
    CHECK(test, result_bench_failed(&failed));
    CHECK_EQ_U64(test, failed.reason, why);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_FREE);
}

static const char again_words[] = "docker-harvest-againhooks7\0007\0007\0007";
static const char clear_words[] = "docker-harvest-clearhooks7\0007";

static void first_container_removed(ctest_t *test, int32_t code) {
    wanted_is(test, STEPS_HARVEST_CLEAR, clear_words, sizeof clear_words);
    result_bench_steps(STEPS_HARVEST_CLEAR, STEPS_SCAN);
    CHECK_EQ_U64(test, result_bench_exit(7, code, false), EVTEST_OK);
}

static void harvest_runs_again(ctest_t *test) {
    first_container_removed(test, 0);
    wanted_is(test, STEPS_HARVEST_AGAIN, again_words, sizeof again_words);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].chunks[RUN_RESULT_OUT], 0u);
    harvest_ends(test);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_READY), 0u);
    result_bench_steps(STEPS_HARVEST_AGAIN, STEPS_SCAN);
    harvest_ends(test);
    CHECK(test, result_bench_ready(&held, NULL, 0u));
    CHECK_EQ_U64(test, held.verdict, RUN_PATCH_EMPTY);
}

static void stale_chunk(ctest_t *test) {
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, 10u}), EVTEST_OK);
}

static void t_a_restart_runs_the_harvest_once_more_under_its_own_name(ctest_t *test) {
    start(test);
    stale_chunk(test);
    end_says(test, RUN_LOST);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    harvest_runs_again(test);
}

static void t_an_unknown_harvest_runs_once_more(ctest_t *test) {
    start(test);
    stale_chunk(test);
    end_says(test, RUN_PROC_UNKNOWN);
    harvest_runs_again(test);
}

static void t_a_first_container_that_stays_means_no_second_harvest(ctest_t *test) {
    start(test);
    end_says(test, RUN_PROC_UNKNOWN);
    first_container_removed(test, 1);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    failed_is(test, RUN_RESULT_WHY_ENDED);
}

static void t_a_removal_past_its_limit_means_no_second_harvest(ctest_t *test) {
    start(test);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    result_bench_steps(STEPS_HARVEST_CLEAR, STEPS_SCAN);
    end_says(test, RUN_PROC_TIMED_OUT);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    failed_is(test, RUN_RESULT_WHY_ENDED);
}

static uint64_t sent(ctest_t *test, const char *words, size_t len) {
    run_wanted want = {0};
    CHECK(test, result_bench_wanted(&want, now_words, sizeof now_words));
    CHECK_EQ_MEM(test, now_words, (size_t)want.program_bytes + want.cwd_bytes + want.args_bytes, words, len);
    return want.run_id;
}

static void removed_then_failed(ctest_t *test, uint64_t step) {
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_REMOVING);
    CHECK_EQ_U64(test, result_bench_step_exit(step, 0), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    failed_is(test, RUN_RESULT_WHY_ENDED);
}

static void t_a_harvest_that_did_not_leave_by_itself_is_removed_first(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        start(test);
        end_says(test, kinds[index]);
        removed_then_failed(test, sent(test, clear_words, sizeof clear_words));
    }
}

static void second_harvest_unknown(ctest_t *test) {
    start(test);
    end_says(test, RUN_PROC_UNKNOWN);
    first_container_removed(test, 0);
    result_bench_steps(STEPS_HARVEST_AGAIN, STEPS_SCAN);
    end_says(test, RUN_PROC_UNKNOWN);
}

static void t_a_second_unknown_harvest_removes_its_own_container(ctest_t *test) {
    second_harvest_unknown(test);
    removed_then_failed(test, sent(test, clear_words, sizeof clear_words));
}

static void t_a_harvest_container_that_stays_ends_the_run_and_holds_nothing(ctest_t *test) {
    uint64_t step;
    start(test);
    end_says(test, RUN_PROC_TIMED_OUT);
    step = sent(test, clear_words, sizeof clear_words);
    CHECK_EQ_U64(test, result_bench_step_exit(step, 1), EVTEST_OK);
    step = sent(test, clear_words, sizeof clear_words);
    CHECK_EQ_U64(test, result_bench_step_exit(step, 1), EVTEST_OK);
    failed_is(test, RUN_RESULT_WHY_ENDED);
}

static void t_a_second_lost_harvest_fails(ctest_t *test) {
    uint64_t step;
    start(test);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    first_container_removed(test, 0);
    result_bench_steps(STEPS_HARVEST_AGAIN, STEPS_SCAN);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    step = sent(test, clear_words, sizeof clear_words);
    end_says(test, RUN_LOST);
    removed_then_failed(test, step);
}

static void t_a_harvest_past_its_deadline_fails(ctest_t *test) {
    start(test);
    CHECK_EQ_U64(test, result_bench_deadline(7), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    failed_is(test, RUN_RESULT_WHY_ENDED);
}

static void scan_started(ctest_t *test, run_wanted *first) {
    start(test);
    CHECK_EQ_U64(test, result_bench_output(7, (result_bench_piece){PROC_STREAM_STDOUT, 0, added, sizeof added - 1u}), EVTEST_OK);
    harvest_ends(test);
    CHECK(test, result_bench_wanted(first, first_words, sizeof first_words));
}

static void t_a_restart_runs_the_scan_once_more(ctest_t *test) {
    run_wanted first = {0};
    scan_started(test, &first);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    wanted_is(test, STEPS_SCAN_AGAIN, first_words, (size_t)first.program_bytes + first.cwd_bytes + first.args_bytes);
    CHECK_EQ_U64(test, result_bench_lost_scan(7), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
    scan_says(test, 0);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_CHECK), 0u);
    result_bench_steps(STEPS_HARVEST, STEPS_SCAN_AGAIN);
    scan_says(test, 0);
    CHECK(test, result_bench_ready(&held, rows, sizeof rows));
    CHECK_EQ_U64(test, held.verdict, RUN_PATCH_GOOD);
}

static void t_a_second_lost_scan_fails(ctest_t *test) {
    run_wanted first = {0};
    scan_started(test, &first);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    result_bench_steps(STEPS_HARVEST, STEPS_SCAN_AGAIN);
    CHECK_EQ_U64(test, result_bench_lost_scan(7), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    failed_is(test, RUN_RESULT_WHY_UNCHECKED);
}

static const char remove_words[] = "docker-agent-clearhooks7";

static uint64_t wanted_step(ctest_t *test) {
    run_wanted want = {0};
    CHECK(test, result_bench_wanted(&want, now_words, sizeof now_words));
    CHECK_EQ_MEM(test, now_words, (size_t)want.program_bytes + want.cwd_bytes + want.args_bytes, remove_words,
                 sizeof remove_words);
    return want.run_id;
}

static void cut_short(ctest_t *test, uint8_t cause) {
    CHECK(test, result_bench_open());
    CHECK_EQ_U64(test, result_bench_cut_short(7, cause), EVTEST_OK);
    CHECK_EQ_U64(test, wanted_step(test), steps_id(7, STEPS_AGENT_CLEAR));
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_REMOVING);
}

static void t_every_agent_end_is_removed_before_it_is_harvested(ctest_t *test) {
    static const uint8_t causes[] = {RUN_AGENT_CAUSE_NONE, RUN_AGENT_CAUSE_EXIT, RUN_AGENT_CAUSE_WALL,
                                     RUN_AGENT_CAUSE_STOPPED, RUN_AGENT_CAUSE_KILLED, RUN_AGENT_CAUSE_LOST,
                                     RUN_AGENT_CAUSE_SIGNAL, RUN_AGENT_CAUSE_REFUSED};
    for (size_t index = 0; index < sizeof causes / sizeof causes[0]; index++) {
        cut_short(test, causes[index]);
        CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 1u);
        CHECK_EQ_U64(test, result_bench_step_exit(steps_id(7, STEPS_AGENT_CLEAR), 0), EVTEST_OK);
        wanted_is(test, STEPS_HARVEST, "docker-harvesthooks7\0007\0007\0007", sizeof "docker-harvesthooks7\0007\0007\0007");
        CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_WAITING);
    }
}

static void t_a_restart_during_a_removal_sends_it_again(ctest_t *test) {
    cut_short(test, RUN_AGENT_CAUSE_LOST);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    CHECK(test, wanted_step(test) != steps_id(7, STEPS_AGENT_CLEAR));
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
}

static void no_place(ctest_t *test) {
    cut_short(test, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, result_bench_refused_step(steps_id(7, STEPS_AGENT_CLEAR), RUN_REFUSED_AT_CAPACITY), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_QUEUED);
}

static void sent_again_and_harvested(ctest_t *test) {
    uint64_t step = wanted_step(test);
    CHECK(test, step != steps_id(7, STEPS_AGENT_CLEAR) && step != steps_id(7, STEPS_AGENT_CLEAR_AGAIN));
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_REMOVING);
    CHECK_EQ_U64(test, result_bench_step_exit(step, 0), EVTEST_OK);
    wanted_is(test, STEPS_HARVEST, "docker-harvesthooks7\0007\0007\0007", sizeof "docker-harvesthooks7\0007\0007\0007");
}

static void t_no_place_waits_for_the_next_end_and_never_holds(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_EXITED, RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN,
                                     RUN_PROC_START_REFUSED};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        no_place(test);
        CHECK_EQ_U64(test, result_bench_other_end(kinds[index], steps_id(99, STEPS_PULL)), EVTEST_OK);
        sent_again_and_harvested(test);
    }
}

static void t_a_removal_without_a_place_is_sent_at_the_next_start(ctest_t *test) {
    no_place(test);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    sent_again_and_harvested(test);
}

static void t_a_removal_that_cannot_start_gets_a_second_try_before_it_holds(ctest_t *test) {
    cut_short(test, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, result_bench_other_end(RUN_PROC_START_REFUSED, steps_id(7, STEPS_AGENT_CLEAR)), EVTEST_OK);
    CHECK_EQ_U64(test, wanted_step(test), steps_id(7, STEPS_AGENT_CLEAR_AGAIN));
    CHECK_EQ_U64(test, result_bench_other_end(RUN_PROC_START_REFUSED, steps_id(7, STEPS_AGENT_CLEAR_AGAIN)), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_HELD);
}

CTEST_SUITE("run_result",
            {"every_agent_end_is_removed_before_it_is_harvested", t_every_agent_end_is_removed_before_it_is_harvested},
            {"a_restart_during_a_removal_sends_it_again", t_a_restart_during_a_removal_sends_it_again},
            {"a_patch_waits_for_the_scan_of_the_key", t_a_patch_waits_for_the_scan_of_the_key},
            {"a_found_key_or_an_unchecked_patch_is_never_ready", t_a_found_key_or_an_unchecked_patch_is_never_ready},
            {"no_place_waits_for_the_next_end", t_no_place_waits_for_the_next_end_and_never_holds},
            {"a_removal_without_a_place_is_sent_at_start", t_a_removal_without_a_place_is_sent_at_the_next_start},
            {"a_removal_that_cannot_start_gets_a_second_try",
             t_a_removal_that_cannot_start_gets_a_second_try_before_it_holds},
            {"a_harvest_that_did_not_leave_is_removed_first", t_a_harvest_that_did_not_leave_by_itself_is_removed_first},
            {"a_second_unknown_harvest_removes_its_own", t_a_second_unknown_harvest_removes_its_own_container},
            {"a_harvest_container_that_stays_holds_nothing",
             t_a_harvest_container_that_stays_ends_the_run_and_holds_nothing},
            {"an_ended_run_is_harvested", t_an_ended_run_is_harvested},
            {"a_fifth_run_is_refused", t_a_fifth_run_is_refused},
            {"a_good_patch_is_ready_with_its_report", t_a_good_patch_is_ready_with_its_report},
            {"the_answers_are_told_when_the_run_is_ready", t_the_answers_are_told_when_the_run_is_ready},
            {"a_report_without_answers_tells_nothing", t_a_report_without_answers_tells_nothing},
            {"many_answers_stop_at_a_byte", t_many_answers_stop_at_a_byte},
            {"no_output_and_too_much_output_are_ready_unread", t_no_output_and_too_much_output_are_ready_unread},
            {"a_cut_harvest_has_no_patch_and_no_report", t_a_cut_harvest_has_no_patch_and_no_report},
            {"split_output_a_lost_blob_and_a_bad_exit_fail", t_split_output_a_lost_blob_and_a_bad_exit_fail},
            {"every_other_end_fails_the_harvest", t_every_other_end_fails_the_harvest},
            {"a_restart_runs_the_harvest_once_more_under_its_own_name", t_a_restart_runs_the_harvest_once_more_under_its_own_name},
            {"an_unknown_harvest_runs_once_more", t_an_unknown_harvest_runs_once_more},
            {"a_first_container_that_stays_means_no_second_harvest", t_a_first_container_that_stays_means_no_second_harvest},
            {"a_removal_past_its_limit_means_no_second_harvest", t_a_removal_past_its_limit_means_no_second_harvest},
            {"a_second_lost_harvest_fails", t_a_second_lost_harvest_fails},
            {"a_harvest_past_its_deadline_fails", t_a_harvest_past_its_deadline_fails},
            {"a_restart_runs_the_scan_once_more", t_a_restart_runs_the_scan_once_more},
            {"a_second_lost_scan_fails", t_a_second_lost_scan_fails})
