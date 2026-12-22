#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_pull/tests/pull_bench.h"

static const char tail_77[] = "gh-pullgh77";
static const char tail_11[] = "gh-pullgh11";
static const char tail_12[] = "gh-pullgh12";
static const char pending_line[] = "OPEN 5 3 2\n";
static const char failure_line[] = "OPEN 5 4 0\n";
static const char merged_line[] = "MERGED 5 5 0\n";
static const char partial_merged_line[] = "MERGED 5 4 0\n";

static bool start_question(ctest_t *test, uint64_t run_id, uint32_t pull) {
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(run_id, 42u, pull), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(29u, 30u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    return pull_bench_asking_step() != 0u;
}

static bool one_answer(ctest_t *test, uint64_t step_id, const char *text, const run_pull_seen *seen) {
    CHECK_EQ_I64(test, pull_bench_output(step_id, text), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 1u);
    return pull_bench_has(RUN_PULL_SEEN, seen, sizeof *seen);
}

static bool silent_answer(ctest_t *test, uint64_t step_id, const char *text) {
    CHECK_EQ_I64(test, pull_bench_output(step_id, text), EVTEST_OK);
    return pull_bench_kinds(RUN_PULL_SEEN) == 0u;
}

static bool next_question(ctest_t *test, uint32_t missed) {
    CHECK_EQ_I64(test, pull_bench_tick(missed, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    return pull_bench_asking_step() != 0u;
}

static void t_first_question_is_thirty_seconds_after_published(ctest_t *test) {
    run_wanted fixed;
    uint64_t step;
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(1000u, 42u, 77u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 30u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->life_s, RUN_PULL_LIFE_S);
    CHECK_EQ_I64(test, pull_bench_tick(28u, 29u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 1u);
    CHECK_EQ_I64(test, pull_bench_tick(0u, 30u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    step = pull_bench_asking_step();
    CHECK(test, step != 0u);
    CHECK(test, steps_id(pull_bench_slot(1000u)->step_run, STEPS_PULL) == step);
    CHECK(test, pull_bench_wanted(tail_77, sizeof tail_77, &fixed));
    CHECK_EQ_U64(test, fixed.run_id, step);
    CHECK_EQ_U64(test, fixed.wall_limit_ms, 120000u);
    CHECK_EQ_U64(test, fixed.stream_mask, 3u);
    CHECK_EQ_U64(test, fixed.arg_count, 1u);
    CHECK_EQ_U64(test, fixed.program_bytes, 7u);
    CHECK_EQ_U64(test, fixed.cwd_bytes, 2u);
    CHECK_EQ_U64(test, fixed.args_bytes, 3u);
}

static void t_a_pending_answer_waits_sixty_seconds(ctest_t *test) {
    run_pull_seen seen = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 3u, .failed = 0u, .pending = 2u,
                          .state = PULL_OPEN};
    uint64_t step;
    CHECK(test, start_question(test, 1000u, 77u));
    step = pull_bench_asking_step();
    CHECK(test, one_answer(test, step, pending_line, &seen));
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 1u);
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->misses, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 60u);
    CHECK_EQ_I64(test, pull_bench_tick(58u, 118u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, next_question(test, 0u));
    CHECK(test, pull_bench_asking_step() != step);
}

static void t_a_settled_answer_waits_three_hundred_seconds(ctest_t *test) {
    run_pull_seen seen = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 5u, .failed = 0u, .pending = 0u,
                          .state = PULL_OPEN};
    uint64_t step;
    CHECK(test, start_question(test, 1000u, 77u));
    step = pull_bench_asking_step();
    CHECK(test, one_answer(test, step, "OPEN 5 5 0\n", &seen));
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 300u);
    CHECK_EQ_I64(test, pull_bench_tick(298u, 600u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, next_question(test, 0u));
}

static void t_a_merged_pull_is_not_asked_again(ctest_t *test) {
    run_pull_seen seen = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 5u, .failed = 0u, .pending = 0u,
                          .state = PULL_MERGED};
    uint64_t step;
    CHECK(test, start_question(test, 1000u, 77u));
    step = pull_bench_asking_step();
    CHECK(test, one_answer(test, step, merged_line, &seen));
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->seen.state, PULL_MERGED);
    CHECK_EQ_I64(test, pull_bench_tick(UINT32_MAX, 1000u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, pull_bench_tick(0u, 1001u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
}

static void t_no_question_after_a_day(ctest_t *test) {
    run_pull_seen seen = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 3u, .failed = 0u, .pending = 2u,
                          .state = PULL_OPEN};
    uint64_t step;
    CHECK(test, start_question(test, 1000u, 77u));
    step = pull_bench_asking_step();
    CHECK(test, one_answer(test, step, pending_line, &seen));
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(86369u, 86400u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->life_s, 0u);
    CHECK_EQ_I64(test, pull_bench_tick(0u, 86401u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
}

static void t_the_same_answer_twice_gives_one_event(ctest_t *test) {
    run_pull_seen first = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 4u, .failed = 0u, .pending = 1u,
                           .state = PULL_OPEN};
    uint64_t one;
    uint64_t two;
    CHECK(test, start_question(test, 1000u, 77u));
    one = pull_bench_asking_step();
    CHECK(test, one_answer(test, one, "OPEN 5 4 1\n", &first));
    CHECK_EQ_I64(test, pull_bench_exit(one, 0, 1u), EVTEST_OK);
    CHECK(test, next_question(test, 59u));
    two = pull_bench_asking_step();
    CHECK(test, two != one);
    CHECK(test, silent_answer(test, two, "OPEN 5 4 1\n"));
    CHECK_EQ_I64(test, pull_bench_exit(two, 0, 1u), EVTEST_OK);
    CHECK(test, next_question(test, 59u));
    CHECK(test, pull_bench_kinds(RUN_WANTED) == 1u && pull_bench_asking_step() != two);
}

static bool answer_cycle(ctest_t *test, uint64_t step_id, const char *text, const run_pull_seen *seen) {
    if (!one_answer(test, step_id, text, seen)) return false;
    return pull_bench_exit(step_id, 0, 1u) == EVTEST_OK;
}

static void t_pending_failed_merged_give_three_events(ctest_t *test) {
    run_pull_seen pending = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 4u, .failed = 0u, .pending = 1u,
                             .state = PULL_OPEN};
    run_pull_seen failed = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 4u, .failed = 1u, .pending = 0u,
                            .state = PULL_OPEN};
    run_pull_seen merged = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 4u, .failed = 1u, .pending = 0u,
                            .state = PULL_MERGED};
    uint64_t step;
    CHECK(test, start_question(test, 1000u, 77u));
    step = pull_bench_asking_step();
    CHECK(test, answer_cycle(test, step, "OPEN 5 4 1\n", &pending));
    CHECK(test, next_question(test, 59u));
    step = pull_bench_asking_step();
    CHECK(test, answer_cycle(test, step, failure_line, &failed));
    CHECK(test, next_question(test, 299u));
    step = pull_bench_asking_step();
    CHECK(test, answer_cycle(test, step, partial_merged_line, &merged));
}

static void t_misses_wait_60_120_240_300_300_and_a_good_answer_clears_them(ctest_t *test) {
    static const uint32_t waits[] = {60u, 120u, 240u, 300u, 300u};
    run_pull_seen settled = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 5u, .failed = 0u, .pending = 0u,
                             .state = PULL_OPEN};
    uint64_t step;
    CHECK(test, start_question(test, 1000u, 77u));
    for (uint32_t index = 0; index < 5u; index++) {
        step = pull_bench_asking_step();
        CHECK(test, step != 0u);
        CHECK_EQ_I64(test, pull_bench_end(RUN_PROC_KILLED, step), EVTEST_OK);
        CHECK_EQ_U64(test, pull_bench_slot(1000u)->misses, index + 1u);
        CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, waits[index]);
        if (index == 4u) break;
        CHECK_EQ_I64(test, pull_bench_tick(waits[index] - 2u, 100u), EVTEST_OK);
        CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
        CHECK(test, next_question(test, 0u));
    }
    CHECK_EQ_I64(test, pull_bench_tick(298u, 500u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, next_question(test, 0u));
    step = pull_bench_asking_step();
    CHECK(test, one_answer(test, step, "OPEN 5 5 0\n", &settled));
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->misses, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 300u);
}

static void t_two_pulls_due_at_once_ask_one_child_at_a_time(ctest_t *test) {
    run_wanted fixed;
    uint64_t first;
    uint64_t second;
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(1000u, 42u, 11u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_published(1001u, 43u, 12u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(29u, 30u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, pull_bench_wanted(tail_11, sizeof tail_11, &fixed));
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 1u);
    CHECK_EQ_U64(test, pull_bench_slot(1001u)->asking, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1001u)->left_s, 0u);
    CHECK_EQ_I64(test, pull_bench_tick(0u, 31u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    first = pull_bench_asking_step();
    CHECK_EQ_I64(test, pull_bench_end(RUN_PROC_KILLED, first), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 0u);
    CHECK_EQ_I64(test, pull_bench_tick(0u, 32u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, pull_bench_wanted(tail_12, sizeof tail_12, &fixed));
    second = pull_bench_asking_step();
    CHECK(test, second != 0u && second != first);
    CHECK_EQ_U64(test, pull_bench_slot(1001u)->asking, 1u);
}

static void t_a_step_of_field_24_is_ignored(ctest_t *test) {
    uint64_t step;
    uint64_t other;
    CHECK(test, start_question(test, 1000u, 77u));
    step = pull_bench_asking_step();
    other = steps_id(pull_bench_slot(1000u)->step_run, STEPS_PUBLISH_FIRST);
    CHECK(test, other != 0u && other != step);
    CHECK_EQ_I64(test, pull_bench_output(other, pending_line), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->has, 0u);
    CHECK_EQ_I64(test, pull_bench_end(RUN_PROC_KILLED, other), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 1u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->misses, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->left_s, 0u);
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->asking, 0u);
    CHECK_EQ_U64(test, pull_bench_slot(1000u)->misses, 1u);
}

static void t_a_refold_gives_the_same_state(ctest_t *test) {
    run_pull_table before;
    run_pull_seen pending = {.run_id = 1000u, .pull = 77u, .total = 5u, .passed = 3u, .failed = 0u, .pending = 2u,
                             .state = PULL_OPEN};
    uint64_t step;
    CHECK(test, start_question(test, 1000u, 77u));
    step = pull_bench_asking_step();
    CHECK(test, answer_cycle(test, step, pending_line, &pending));
    CHECK(test, next_question(test, 59u));
    step = pull_bench_asking_step();
    CHECK(test, silent_answer(test, step, pending_line));
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    memcpy(&before, pull_bench_table(), sizeof before);
    CHECK_EQ_I64(test, pull_bench_refold(), EVTEST_OK);
    CHECK(test, memcmp(&before, pull_bench_table(), sizeof before) == 0);
}

CTEST_SUITE("run_pull",
            {"first_question_is_thirty_seconds_after_published", t_first_question_is_thirty_seconds_after_published},
            {"a_pending_answer_waits_sixty_seconds", t_a_pending_answer_waits_sixty_seconds},
            {"a_settled_answer_waits_three_hundred_seconds", t_a_settled_answer_waits_three_hundred_seconds},
            {"a_merged_pull_is_not_asked_again", t_a_merged_pull_is_not_asked_again},
            {"no_question_after_a_day", t_no_question_after_a_day},
            {"the_same_answer_twice_gives_one_event", t_the_same_answer_twice_gives_one_event},
            {"pending_failed_merged_give_three_events", t_pending_failed_merged_give_three_events},
            {"misses_wait_60_120_240_300_300_and_a_good_answer_clears_them",
             t_misses_wait_60_120_240_300_300_and_a_good_answer_clears_them},
            {"two_pulls_due_at_once_ask_one_child_at_a_time", t_two_pulls_due_at_once_ask_one_child_at_a_time},
            {"a_step_of_field_24_is_ignored", t_a_step_of_field_24_is_ignored},
            {"a_refold_gives_the_same_state", t_a_refold_gives_the_same_state})
