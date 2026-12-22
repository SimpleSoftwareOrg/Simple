#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/screen_bench.h"

enum { BURST = 60, BURST_KEPT = 48, BURST_FIRST = 12, LINE = 4, TENS = 10 };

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
    uint64_t run_id;
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_press(RUN_BUTTON_START), EVTEST_OK);
    run_id = screen_bench_view()->run_id;
    CHECK_EQ_I64(test, screen_bench_cloned(run_id), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_answer(RUN_PROC_STARTED, run_id), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_RUNNING);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    return run_id;
}

static uint64_t pressed_start(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_press(RUN_BUTTON_START), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_STARTING);
    return screen_bench_view()->run_id;
}

static void t_start_asks_for_one_brief(ctest_t *test) {
    run_brief_wanted want = {.wall_limit_ms = RUN_SCREEN_WALL_MS, .issue = RUN_SCREEN_ISSUE};
    want.run_id = pressed_start(test);
    CHECK(test, want.run_id != 0u);
    CHECK(test, screen_bench_has(RUN_BRIEF_WANTED, &want, sizeof want));
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_PROC_START_WANTED), 0u);
    CHECK_EQ_I64(test, screen_bench_press(RUN_BUTTON_START), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_BRIEF_WANTED), 0u);
    CHECK_EQ_U64(test, screen_bench_view()->run_id, want.run_id);
}

static void t_a_failed_brief_or_clone_ends_the_run(ctest_t *test) {
    uint64_t run_id = pressed_start(test);
    CHECK_EQ_I64(test, screen_bench_fail(RUN_BRIEF_FAILED, run_id + 1u, RUN_BRIEF_WHY_EXIT), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_STARTING);
    CHECK_EQ_I64(test, screen_bench_fail(RUN_BRIEF_FAILED, run_id, RUN_BRIEF_WHY_EXIT), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_ENDED);
    CHECK_EQ_U64(test, screen_bench_view()->ending, RUN_SCREEN_END_REFUSED);
    run_id = pressed_start(test);
    CHECK_EQ_I64(test, screen_bench_briefed(run_id), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_fail(RUN_CLONE_FAILED, run_id, RUN_CLONE_WHY_EXIT), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_ENDED);
    CHECK_EQ_U64(test, screen_bench_view()->ending, RUN_SCREEN_END_REFUSED);
}

static void t_a_stop_waits_for_the_brief_and_ends_the_clone(ctest_t *test) {
    uint64_t run_id = pressed_start(test);
    run_container_stop stop = {.run_id = run_id};
    CHECK_EQ_I64(test, screen_bench_press(RUN_BUTTON_STOP), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_CONTAINER_STOP), 0u);
    CHECK_EQ_U64(test, screen_bench_view()->stopping, 0u);
    CHECK_EQ_I64(test, screen_bench_briefed(run_id), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_press(RUN_BUTTON_STOP), EVTEST_OK);
    CHECK(test, screen_bench_has(RUN_CONTAINER_STOP, &stop, sizeof stop));
    CHECK_EQ_I64(test, screen_bench_fail(RUN_CLONE_FAILED, run_id, RUN_CLONE_WHY_STOPPED), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_ENDED);
    CHECK_EQ_U64(test, screen_bench_view()->ending, RUN_SCREEN_END_KILLED);
}

static void t_stop_kills_once_and_shows_killed(ctest_t *test) {
    uint64_t run_id = started_run(test);
    run_container_stop stop = {.run_id = run_id};
    CHECK_EQ_I64(test, screen_bench_press(RUN_BUTTON_STOP), EVTEST_OK);
    CHECK(test, screen_bench_has(RUN_CONTAINER_STOP, &stop, sizeof stop));
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_PROC_KILL_WANTED), 1u);
    CHECK_EQ_U64(test, screen_bench_view()->stopping, 1u);
    CHECK_EQ_I64(test, screen_bench_press(RUN_BUTTON_STOP), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_CONTAINER_STOP), 0u);
    CHECK_EQ_I64(test, screen_bench_answer(RUN_PROC_KILLED, run_id), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_ENDED);
    CHECK_EQ_U64(test, screen_bench_view()->ending, RUN_SCREEN_END_KILLED);
    CHECK_EQ_U64(test, screen_bench_view()->stopping, 0u);
}

static uint8_t ended_by(uint16_t kind) {
    uint64_t run_id;
    if (!screen_bench_open() || screen_bench_press(RUN_BUTTON_START) != EVTEST_OK) return UINT8_MAX;
    run_id = screen_bench_view()->run_id;
    if (screen_bench_cloned(run_id) != EVTEST_OK) return UINT8_MAX;
    if (kind != RUN_PROC_START_REFUSED && screen_bench_answer(RUN_PROC_STARTED, run_id) != EVTEST_OK) return UINT8_MAX;
    if (screen_bench_answer(kind, run_id) != EVTEST_OK) return UINT8_MAX;
    return screen_bench_view()->phase == RUN_SCREEN_ENDED ? screen_bench_view()->ending : UINT8_MAX;
}

static void t_each_end_is_shown(ctest_t *test) {
    CHECK_EQ_U64(test, ended_by(RUN_PROC_EXITED), RUN_SCREEN_END_EXITED);
    CHECK_EQ_I64(test, screen_bench_view()->code, SCREEN_BENCH_CODE);
    CHECK_EQ_U64(test, ended_by(RUN_PROC_TIMED_OUT), RUN_SCREEN_END_TIMED_OUT);
    CHECK_EQ_U64(test, ended_by(RUN_PROC_UNKNOWN), RUN_SCREEN_END_UNKNOWN);
    CHECK_EQ_U64(test, ended_by(RUN_PROC_START_REFUSED), RUN_SCREEN_END_REFUSED);
}

static void t_output_is_asked_on_the_next_tick(ctest_t *test) {
    uint64_t run_id = started_run(test);
    clock_wake wake = {.after_s = 1u, .from_s = 0u};
    run_output_wanted ask = {.run_id = run_id, .first = 0u, .count = 2u, .stream = PROC_STREAM_STDERR};
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDERR, 0u, "one\ntwo\n"), EVTEST_OK);
    CHECK(test, screen_bench_has(RUN_CLOCK_WAKE, &wake, sizeof wake));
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
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_CLOCK_WAKE), 0u);
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDOUT, 0u, "out\n"), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_CLOCK_WAKE), 0u);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WANTED), 0u);
}

static void t_a_restart_shows_unknown_and_keeps_the_log(ctest_t *test) {
    uint64_t run_id = started_run(test);
    CHECK_EQ_I64(test, screen_bench_output(run_id, PROC_STREAM_STDERR, 0u, "one\n"), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->log_count, 1u);
    CHECK_EQ_I64(test, screen_bench_restart(), EVTEST_OK);
    CHECK(test, screen_bench_kinds(RUN_LOST) >= 1u);
    CHECK_EQ_U64(test, screen_bench_view()->phase, RUN_SCREEN_ENDED);
    CHECK_EQ_U64(test, screen_bench_view()->ending, RUN_SCREEN_END_UNKNOWN);
    CHECK_EQ_U64(test, screen_bench_view()->log_count, 1u);
}

CTEST_SUITE("run_screen",
            {"start_asks_for_one_brief", t_start_asks_for_one_brief},
            {"a_failed_brief_or_clone_ends_the_run", t_a_failed_brief_or_clone_ends_the_run},
            {"a_stop_waits_for_the_brief_and_ends_the_clone", t_a_stop_waits_for_the_brief_and_ends_the_clone},
            {"stop_kills_once_and_shows_killed", t_stop_kills_once_and_shows_killed},
            {"each_end_is_shown", t_each_end_is_shown},
            {"output_is_asked_on_the_next_tick", t_output_is_asked_on_the_next_tick},
            {"a_burst_keeps_the_last_48_lines", t_a_burst_keeps_the_last_48_lines},
            {"other_runs_and_stdout_are_ignored", t_other_runs_and_stdout_are_ignored},
            {"a_restart_shows_unknown_and_keeps_the_log", t_a_restart_shows_unknown_and_keeps_the_log})
