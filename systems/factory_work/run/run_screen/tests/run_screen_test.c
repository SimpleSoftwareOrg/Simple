#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/screen_bench.h"

enum { BURST = 60, BURST_KEPT = 48, BURST_FIRST = 12, LINE = 4, TENS = 10, RUN = 1000, NEXT = 2000, MINUTE = 60 };

static char burst[BURST * LINE + 1];

static const char *burst_text(void) {
    for (uint32_t index = 0; index < BURST; index++) {
        burst[index * LINE] = 'l';
        burst[index * LINE + 1] = (char)('0' + index / TENS);
        burst[index * LINE + 2] = (char)('0' + index % TENS);
        burst[index * LINE + 3] = '\n';
    }
    burst[BURST * LINE] = 0;
    return burst;
}

static uint64_t started_run(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_run(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_begin(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_started(RUN), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->run_id, RUN);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    return RUN;
}

static bool answers(uint8_t verb, uint8_t source, uint8_t answer) {
    run_answered event = {.run_id = RUN, .issue = SCREEN_BENCH_ISSUE, .verb = verb, .source = source, .answer = answer};
    return screen_bench_reply(&event) == EVTEST_OK;
}

static void t_a_taken_start_opens_the_run(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK(test, answers(RUN_VERB_START, RUN_SOURCE_SCREEN, RUN_ANSWER_BUSY));
    CHECK_EQ_U64(test, screen_bench_view()->run_id, 0u);
    CHECK_EQ_U64(test, screen_bench_view()->answer, RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, screen_bench_view()->verb, RUN_VERB_START);
    CHECK_EQ_U64(test, screen_bench_wakes(), 0u);
    CHECK(test, answers(RUN_VERB_START, RUN_SOURCE_TOOL, RUN_ANSWER_TAKEN));
    CHECK_EQ_U64(test, screen_bench_view()->run_id, RUN);
    CHECK_EQ_U64(test, screen_bench_view()->answer, 0u);
    CHECK_EQ_U64(test, screen_bench_wakes(), 1u);
}

static void t_only_answers_to_the_screen_are_shown(ctest_t *test) {
    (void)started_run(test);
    CHECK(test, answers(RUN_VERB_PUBLISH, RUN_SOURCE_TOOL, RUN_ANSWER_WRONG_STATE));
    CHECK_EQ_U64(test, screen_bench_view()->answer, 0u);
    CHECK(test, answers(RUN_VERB_PUBLISH, RUN_SOURCE_SCREEN, RUN_ANSWER_WRONG_STATE));
    CHECK_EQ_U64(test, screen_bench_view()->answer, RUN_ANSWER_WRONG_STATE);
    CHECK_EQ_U64(test, screen_bench_view()->verb, RUN_VERB_PUBLISH);
    CHECK(test, answers(RUN_VERB_STOP, RUN_SOURCE_SCREEN, RUN_ANSWER_TAKEN));
    CHECK_EQ_U64(test, screen_bench_view()->answer, 0u);
    CHECK_EQ_U64(test, screen_bench_view()->stopping, 1u);
}

static void t_a_live_run_ticks_until_the_agent_ends(ctest_t *test) {
    int64_t before;
    uint64_t run_id = started_run(test);
    CHECK_EQ_U64(test, screen_bench_wakes(), 2u);
    before = screen_bench_view()->now_us;
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK(test, screen_bench_view()->now_us > before);
    CHECK(test, run_screen_beats(screen_bench_ledger()));
    CHECK_EQ_I64(test, screen_bench_ended(run_id), EVTEST_OK);
    CHECK(test, !run_screen_beats(screen_bench_ledger()));
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_a_second_run_still_beats_while_the_first_is_harvested(ctest_t *test) {
    static run_ledger_book book;
    book.used = 2;
    book.rows[0] = (run_ledger_row){.run_id = 1, .phase = RUN_PHASE_HARVESTING, .ended_us = 5};
    book.rows[1] = (run_ledger_row){.run_id = 2, .phase = RUN_PHASE_RUNNING};
    CHECK(test, run_screen_beats(&book));
    book.rows[1].ended_us = 9;
    CHECK(test, !run_screen_beats(&book));
}

static void t_the_rows_of_the_patch_are_kept(ctest_t *test) {
    static const char rows[] = "M 1 2 README.md\n";
    uint64_t run_id = started_run(test);
    CHECK_EQ_I64(test, screen_bench_ready(run_id + 1u, rows), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->rows_bytes, 0u);
    CHECK_EQ_I64(test, screen_bench_ready(run_id, rows), EVTEST_OK);
    CHECK_EQ_MEM(test, screen_bench_view()->rows, screen_bench_view()->rows_bytes, rows, sizeof rows - 1u);
    CHECK_EQ_I64(test, screen_bench_run(NEXT), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->rows_bytes, 0u);
}

static void t_long_rows_are_cut_at_a_line(ctest_t *test) {
    static char rows[RUN_SCREEN_ROWS_MAX + LINE];
    static run_view view;
    memset(rows, 'a', sizeof rows);
    run_screen_keep_rows(&view, rows, sizeof rows);
    CHECK_EQ_U64(test, view.rows_bytes, 0u);
    rows[BURST] = '\n';
    rows[RUN_SCREEN_ROWS_MAX] = '\n';
    run_screen_keep_rows(&view, rows, sizeof rows);
    CHECK_EQ_U64(test, view.rows_bytes, BURST + 1u);
    rows[RUN_SCREEN_ROWS_MAX - 1] = '\n';
    run_screen_keep_rows(&view, rows, sizeof rows);
    CHECK_EQ_U64(test, view.rows_bytes, RUN_SCREEN_ROWS_MAX);
}

static void t_output_is_asked_on_the_next_tick(ctest_t *test) {
    uint64_t run_id = started_run(test);
    run_output_wanted ask = {.run_id = run_id, .first = 0u, .count = 2u, .stream = PROC_STREAM_STDERR};
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDERR, 0u, "one\ntwo\n"), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_wakes(), 1u);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK(test, screen_bench_has(RUN_OUTPUT_WANTED, &ask, sizeof ask));
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WINDOW), 1u);
    CHECK_EQ_U64(test, screen_bench_view()->log_count, 2u);
    CHECK_EQ_U64(test, screen_bench_view()->next, 2u);
    CHECK_EQ_MEM(test, screen_bench_view()->text, screen_bench_view()->text_bytes, "one\ntwo\n", 8u);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WANTED), 0u);
}

static void t_a_burst_keeps_the_last_48_lines(ctest_t *test) {
    uint64_t run_id = started_run(test);
    run_output_wanted ask = {.run_id = run_id, .first = BURST_FIRST, .count = BURST_KEPT, .stream = PROC_STREAM_STDERR};
    run_output_wanted more = {.run_id = run_id, .first = BURST, .count = 1u, .stream = PROC_STREAM_STDERR};
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDERR, 0u, burst_text()), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK(test, screen_bench_has(RUN_OUTPUT_WANTED, &ask, sizeof ask));
    CHECK_EQ_U64(test, screen_bench_view()->log_first, BURST_FIRST);
    CHECK_EQ_U64(test, screen_bench_view()->log_count, BURST_KEPT);
    CHECK_EQ_MEM(test, screen_bench_view()->text, LINE, "l12\n", LINE);
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDERR, 1u, "x\n"), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK(test, screen_bench_has(RUN_OUTPUT_WANTED, &more, sizeof more));
    CHECK_EQ_U64(test, screen_bench_view()->log_first, BURST_FIRST + 1u);
    CHECK_EQ_U64(test, screen_bench_view()->log_count, BURST_KEPT);
    CHECK_EQ_U64(test, screen_bench_view()->text_bytes, (BURST_KEPT - 1u) * LINE + 2u);
    CHECK_EQ_MEM(test, screen_bench_view()->text, LINE, "l13\n", LINE);
}

static void t_other_runs_and_stdout_are_ignored(ctest_t *test) {
    uint64_t run_id = started_run(test);
    CHECK_EQ_I64(test, screen_bench_output(run_id + 1u, PROC_STREAM_STDERR, 0u, "no\n"), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_wakes(), 0u);
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDOUT, 0u, "out\n"), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_wakes(), 0u);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WANTED), 0u);
}

static void t_a_restart_keeps_the_log(ctest_t *test) {
    uint64_t run_id = started_run(test);
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDERR, 0u, "one\n"), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->log_count, 1u);
    CHECK_EQ_I64(test, screen_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->run_id, run_id);
    CHECK_EQ_U64(test, screen_bench_view()->log_count, 1u);
}

static bool grows_to(uint32_t wait_s, uint32_t age) {
    screen_bench_wait(wait_s);
    if (screen_bench_tick() != EVTEST_OK) return false;
    return run_screen_age(screen_bench_view()->now_us, screen_bench_issues()) == age;
}

static void t_a_list_grows_old_in_four_wakes(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_U64(test, run_screen_age(screen_bench_view()->now_us, screen_bench_issues()), RUN_SCREEN_AGES);
    CHECK_EQ_I64(test, screen_bench_listed(), EVTEST_OK);
    CHECK(test, screen_bench_wakes_after(MINUTE));
    CHECK(test, grows_to(MINUTE - 1u, RUN_SCREEN_AGE_MINUTE) && screen_bench_wakes_after(4u * MINUTE));
    CHECK(test, grows_to(4u * MINUTE - 1u, RUN_SCREEN_AGE_FIVE) && screen_bench_wakes_after(10u * MINUTE));
    CHECK(test, grows_to(10u * MINUTE - 1u, RUN_SCREEN_AGE_QUARTER) && screen_bench_wakes_after(45u * MINUTE));
    CHECK(test, grows_to(45u * MINUTE - 1u, RUN_SCREEN_AGE_HOUR));
    CHECK_EQ_U64(test, screen_bench_wakes(), 0u);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_a_second_too_early_is_still_young(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_listed(), EVTEST_OK);
    CHECK(test, grows_to(MINUTE - 2u, RUN_SCREEN_AGE_NOW) && screen_bench_wakes_after(1u));
}

static void t_a_restart_knows_the_age(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_listed(), EVTEST_OK);
    screen_bench_wait(5u * MINUTE);
    CHECK_EQ_I64(test, screen_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, run_screen_age(screen_bench_view()->now_us, screen_bench_issues()), RUN_SCREEN_AGE_FIVE);
    CHECK(test, screen_bench_wakes_after(10u * MINUTE - 1u));
}

CTEST_SUITE("run_screen",
            {"a_list_grows_old_in_four_wakes", t_a_list_grows_old_in_four_wakes},
            {"a_second_too_early_is_still_young", t_a_second_too_early_is_still_young},
            {"a_restart_knows_the_age", t_a_restart_knows_the_age},
            {"a_taken_start_opens_the_run", t_a_taken_start_opens_the_run},
            {"only_answers_to_the_screen_are_shown", t_only_answers_to_the_screen_are_shown},
            {"a_live_run_ticks_until_the_agent_ends", t_a_live_run_ticks_until_the_agent_ends},
            {"a_second_run_still_beats_while_the_first_is_harvested", t_a_second_run_still_beats_while_the_first_is_harvested},
            {"the_rows_of_the_patch_are_kept", t_the_rows_of_the_patch_are_kept},
            {"long_rows_are_cut_at_a_line", t_long_rows_are_cut_at_a_line},
            {"output_is_asked_on_the_next_tick", t_output_is_asked_on_the_next_tick},
            {"a_burst_keeps_the_last_48_lines", t_a_burst_keeps_the_last_48_lines},
            {"other_runs_and_stdout_are_ignored", t_other_runs_and_stdout_are_ignored},
            {"a_restart_keeps_the_log", t_a_restart_keeps_the_log})
