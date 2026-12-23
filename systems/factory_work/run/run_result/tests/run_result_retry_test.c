#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_result/tests/result_bench.h"
#include "systems/factory_work/run/steps/steps.h"

static const char remove_words[] = "docker-agent-clearhooks7";
static const char harvest_words[] = "docker-harvesthooks7\0007\0007\0007";
static char now_words[RUN_RESULT_TAIL_MAX];

static uint64_t wanted_step(ctest_t *test) {
    run_wanted want = {0};
    CHECK(test, result_bench_wanted(&want, now_words, sizeof now_words));
    return want.run_id;
}

static void harvests(ctest_t *test) {
    run_wanted want = {0};
    CHECK(test, result_bench_wanted(&want, now_words, sizeof now_words));
    CHECK_EQ_U64(test, want.run_id, steps_id(7, STEPS_HARVEST));
    CHECK_EQ_MEM(test, now_words, (size_t)want.program_bytes + want.cwd_bytes + want.args_bytes, harvest_words,
                 sizeof harvest_words);
}

static void cut_short(ctest_t *test, uint8_t cause) {
    CHECK(test, result_bench_open());
    CHECK_EQ_U64(test, result_bench_cut_short(7, cause), EVTEST_OK);
    CHECK_EQ_U64(test, wanted_step(test), steps_id(7, STEPS_AGENT_CLEAR));
    CHECK_EQ_MEM(test, now_words, sizeof remove_words, remove_words, sizeof remove_words);
}

static void removal_fails_twice(ctest_t *test) {
    cut_short(test, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(7, STEPS_AGENT_CLEAR), 1), EVTEST_OK);
    CHECK_EQ_U64(test, wanted_step(test), steps_id(7, STEPS_AGENT_CLEAR_AGAIN));
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(7, STEPS_AGENT_CLEAR_AGAIN), 1), EVTEST_OK);
}

static void t_a_removal_that_cannot_start_gets_a_second_try_before_it_holds(ctest_t *test) {
    cut_short(test, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, result_bench_other_end(RUN_PROC_START_REFUSED, steps_id(7, STEPS_AGENT_CLEAR)), EVTEST_OK);
    CHECK_EQ_U64(test, wanted_step(test), steps_id(7, STEPS_AGENT_CLEAR_AGAIN));
    CHECK_EQ_U64(test, result_bench_other_end(RUN_PROC_START_REFUSED, steps_id(7, STEPS_AGENT_CLEAR_AGAIN)), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_HELD);
}

static void t_a_container_that_stays_holds_the_run(ctest_t *test) {
    run_patch_failed failed = {0};
    removal_fails_twice(test);
    CHECK(test, result_bench_failed(&failed));
    CHECK_EQ_U64(test, failed.reason, RUN_RESULT_WHY_CONTAINER);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_HELD);
}

static void tried_by_the_clock(ctest_t *test, uint64_t *step) {
    CHECK_EQ_U64(test, result_bench_tick(1u), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 1u);
    *step = wanted_step(test);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_REMOVING);
}

static void t_a_held_container_is_tried_again_by_the_clock(ctest_t *test) {
    uint64_t first;
    uint64_t next;
    removal_fails_twice(test);
    CHECK_EQ_U64(test, result_bench_wakes(), 1u);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S / 2), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    tried_by_the_clock(test, &first);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, result_bench_step_exit(first, 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
    CHECK_EQ_U64(test, result_bench_wakes(), 1u);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_HELD);
    tried_by_the_clock(test, &next);
    CHECK(test, next != first);
    CHECK_EQ_U64(test, result_bench_step_exit(next, 0), EVTEST_OK);
    harvests(test);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
}

static void t_every_end_of_a_try_holds_again(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_PROC_START_REFUSED,
                                     RUN_LOST, RUN_REFUSED};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        uint64_t step;
        removal_fails_twice(test);
        tried_by_the_clock(test, &step);
        if (kinds[index] == RUN_REFUSED) CHECK_EQ_U64(test, result_bench_refused_step(step, RUN_REFUSED_DUPLICATE), EVTEST_OK);
        else if (kinds[index] == RUN_LOST) CHECK_EQ_U64(test, result_bench_overdue(step), EVTEST_OK);
        else CHECK_EQ_U64(test, result_bench_other_end(kinds[index], step), EVTEST_OK);
        CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
        CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
        CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_HELD);
    }
}

static void t_two_held_containers_are_tried_in_one_tick(ctest_t *test) {
    removal_fails_twice(test);
    CHECK_EQ_U64(test, result_bench_cut_short(8, RUN_AGENT_CAUSE_WALL), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(8, STEPS_AGENT_CLEAR), 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(8, STEPS_AGENT_CLEAR_AGAIN), 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(1u), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 2u);
    CHECK(test, result_bench_table()->slots[0].clear_id != result_bench_table()->slots[1].clear_id);
    CHECK_EQ_U64(test, result_bench_table()->slots[1].state, RUN_RESULT_SLOT_REMOVING);
}

static void t_a_try_without_a_place_is_held_again(ctest_t *test) {
    uint64_t step;
    uint64_t next;
    removal_fails_twice(test);
    tried_by_the_clock(test, &step);
    CHECK_EQ_U64(test, result_bench_refused_step(step, RUN_REFUSED_AT_CAPACITY), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_HELD);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
    CHECK_EQ_U64(test, result_bench_other_end(RUN_PROC_EXITED, steps_id(99, STEPS_PULL)), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    tried_by_the_clock(test, &next);
}

static void held_too(ctest_t *test, uint64_t run) {
    CHECK_EQ_U64(test, result_bench_cut_short(run, RUN_AGENT_CAUSE_WALL), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(run, STEPS_AGENT_CLEAR), 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(run, STEPS_AGENT_CLEAR_AGAIN), 1), EVTEST_OK);
}

static void t_every_slot_held_is_tried_in_one_tick(ctest_t *test) {
    removal_fails_twice(test);
    for (uint64_t run = 8; run < 7u + RUN_RESULT_SLOTS; run++) held_too(test, run);
    CHECK_EQ_U64(test, result_bench_tick(1u), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), RUN_RESULT_SLOTS);
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        const run_result_slot *slot = &result_bench_table()->slots[index];
        CHECK_EQ_U64(test, slot->state, RUN_RESULT_SLOT_REMOVING);
        for (uint32_t other = 0; other < index; other++) {
            CHECK(test, slot->clear_id != result_bench_table()->slots[other].clear_id);
        }
    }
}

static void the_older_is_tried_first(ctest_t *test) {
    removal_fails_twice(test);
    CHECK_EQ_U64(test, result_bench_tick(1u), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S / 2), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_cut_short(8, RUN_AGENT_CAUSE_WALL), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(8, STEPS_AGENT_CLEAR), 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(8, STEPS_AGENT_CLEAR_AGAIN), 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(1u), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S / 2 - 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 1u);
}

static void t_the_younger_keeps_its_own_clock(ctest_t *test) {
    the_older_is_tried_first(test);
    CHECK_EQ_U64(test, result_bench_wakes(), 1u);
    CHECK_EQ_U64(test, result_bench_step_exit(result_bench_table()->slots[0].clear_id, 0), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S / 2 + 1), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_U64(test, result_bench_table()->slots[1].state, RUN_RESULT_SLOT_REMOVING);
}

static void t_a_held_container_is_removed_again_at_the_next_start(ctest_t *test) {
    uint64_t step;
    removal_fails_twice(test);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    step = wanted_step(test);
    CHECK(test, step != steps_id(7, STEPS_AGENT_CLEAR));
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_REMOVING);
    CHECK_EQ_U64(test, result_bench_step_exit(step, 0), EVTEST_OK);
    harvests(test);
}

static void removed_and_harvested(ctest_t *test, uint32_t index, uint64_t step) {
    CHECK_EQ_U64(test, result_bench_table()->slots[index].state, RUN_RESULT_SLOT_REMOVING);
    CHECK_EQ_U64(test, result_bench_step_exit(step, 0), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 1u);
}

static void t_two_held_containers_are_removed_at_the_next_start(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    removal_fails_twice(test);
    held_too(test, 8);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 2u);
    first = result_bench_table()->slots[0].clear_id;
    second = result_bench_table()->slots[1].clear_id;
    CHECK(test, first != second);
    removed_and_harvested(test, 0u, first);
    removed_and_harvested(test, 1u, second);
}

static void t_a_queued_removal_is_sent_by_the_clock_when_nothing_else_ends(ctest_t *test) {
    cut_short(test, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, result_bench_refused_step(steps_id(7, STEPS_AGENT_CLEAR), RUN_REFUSED_AT_CAPACITY), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_QUEUED);
    CHECK_EQ_U64(test, result_bench_overdue(steps_id(99, STEPS_PULL)), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(1u), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_REMOVING);
}

static void harvest_refused(ctest_t *test) {
    cut_short(test, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(7, STEPS_AGENT_CLEAR), 0), EVTEST_OK);
    harvests(test);
    CHECK_EQ_U64(test, result_bench_refused_step(steps_id(7, STEPS_HARVEST), RUN_REFUSED_AT_CAPACITY), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
}

static void sent_when_due(ctest_t *test, uint8_t field) {
    CHECK_EQ_U64(test, result_bench_tick(1u), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_U64(test, wanted_step(test), steps_id(7, field));
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
}

static void sent_by_the_clock(ctest_t *test, uint8_t field) {
    CHECK_EQ_U64(test, result_bench_wakes(), 1u);
    sent_when_due(test, field);
}

static void t_a_harvest_without_a_place_waits_for_the_clock(ctest_t *test) {
    harvest_refused(test);
    sent_by_the_clock(test, STEPS_HARVEST);
}

static void t_a_harvest_without_a_place_is_sent_at_the_next_start(ctest_t *test) {
    harvest_refused(test);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    harvests(test);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
}

static void scan_refused(ctest_t *test) {
    result_bench_piece piece = {.stream = PROC_STREAM_STDOUT, .bytes = "diff", .len = 4};
    cut_short(test, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, result_bench_step_exit(steps_id(7, STEPS_AGENT_CLEAR), 0), EVTEST_OK);
    harvests(test);
    CHECK_EQ_U64(test, result_bench_output(7, piece), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_exit(7, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, wanted_step(test), steps_id(7, STEPS_SCAN));
    CHECK_EQ_U64(test, result_bench_refused_step(steps_id(7, STEPS_SCAN), RUN_REFUSED_AT_CAPACITY), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
}

static void t_a_scan_without_a_place_waits_for_the_clock(ctest_t *test) {
    scan_refused(test);
    sent_by_the_clock(test, STEPS_SCAN);
}

static void t_the_said_want_leaves_the_waiting_scan_alone(ctest_t *test) {
    scan_refused(test);
    CHECK_EQ_U64(test, result_bench_want_of(steps_id(7, STEPS_SAID)), EVTEST_OK);
    sent_when_due(test, STEPS_SCAN);
}

static void t_the_said_want_leaves_the_waiting_harvest_alone(ctest_t *test) {
    harvest_refused(test);
    CHECK_EQ_U64(test, result_bench_want_of(steps_id(7, STEPS_SAID)), EVTEST_OK);
    sent_when_due(test, STEPS_HARVEST);
}

static void t_a_step_that_went_out_is_not_sent_again(ctest_t *test) {
    harvest_refused(test);
    sent_by_the_clock(test, STEPS_HARVEST);
    CHECK_EQ_U64(test, result_bench_want_of(steps_id(7, STEPS_SAID)), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_tick(RUN_RESULT_RETRY_S), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
}

CTEST_SUITE("run_result_retry",
            {"a_step_that_went_out_is_not_sent_again", t_a_step_that_went_out_is_not_sent_again},
            {"the_said_want_leaves_the_waiting_scan_alone", t_the_said_want_leaves_the_waiting_scan_alone},
            {"the_said_want_leaves_the_waiting_harvest_alone", t_the_said_want_leaves_the_waiting_harvest_alone},
            {"a_removal_that_cannot_start_gets_a_second_try",
             t_a_removal_that_cannot_start_gets_a_second_try_before_it_holds},
            {"a_container_that_stays_holds_the_run", t_a_container_that_stays_holds_the_run},
            {"a_held_container_is_tried_again_by_the_clock", t_a_held_container_is_tried_again_by_the_clock},
            {"every_end_of_a_try_holds_again", t_every_end_of_a_try_holds_again},
            {"two_held_containers_are_tried_in_one_tick", t_two_held_containers_are_tried_in_one_tick},
            {"a_try_without_a_place_is_held_again", t_a_try_without_a_place_is_held_again},
            {"every_slot_held_is_tried_in_one_tick", t_every_slot_held_is_tried_in_one_tick},
            {"the_younger_keeps_its_own_clock", t_the_younger_keeps_its_own_clock},
            {"a_held_container_is_removed_again_at_the_next_start", t_a_held_container_is_removed_again_at_the_next_start},
            {"two_held_containers_are_removed_at_the_next_start", t_two_held_containers_are_removed_at_the_next_start},
            {"a_queued_removal_is_sent_by_the_clock", t_a_queued_removal_is_sent_by_the_clock_when_nothing_else_ends},
            {"a_harvest_without_a_place_waits_for_the_clock", t_a_harvest_without_a_place_waits_for_the_clock},
            {"a_harvest_without_a_place_is_sent_at_the_next_start", t_a_harvest_without_a_place_is_sent_at_the_next_start},
            {"a_scan_without_a_place_waits_for_the_clock", t_a_scan_without_a_place_waits_for_the_clock})
