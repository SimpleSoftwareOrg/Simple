#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_clone/tests/clone_bench.h"

enum { RUN = 1000, OTHER = 2000, THIRD = 3000, CWD_BYTES = 9 };

typedef struct step_tail {
    const char *bytes;
    uint32_t len;
} step_tail;

static const char base_line[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char other_base[] = "89abcdef0123456789abcdef0123456789abcdef";
static const char size_line[] = "1048576\t.\n";
static const char switch_asked[] = "git-switchruns/1000" "89abcdef0123456789abcdef0123456789abcdef";

static const step_tail tails[CLONE_STEPS] = {
    {"git-cloneruns/1000", 18u},
    {"git-sparseruns/1000", 19u},
    {"git-switchruns/1000HEAD", 24u},
    {"git-unremoteruns/1000", 21u},
    {"git-baseruns/1000", 17u},
    {"du-sizeruns/1000", 16u},
    {"git-gateruns/1000", 17u},
    {"git-followruns/1000", 19u},
    {"git-follow-diffruns/1000", 24u},
};

static bool step_asked(uint8_t step) {
    run_wanted fixed;
    memset(&fixed, 0, sizeof fixed);
    if (!clone_bench_wanted(tails[step].bytes, tails[step].len, &fixed)) return false;
    if (fixed.run_id != clone_step_id(RUN, step) || fixed.task_id != CLONE_BENCH_TASK) return false;
    if (fixed.wall_limit_ms != RUN_CLONE_STEP_WALL_MS || fixed.cwd_bytes != CWD_BYTES) return false;
    return fixed.program_bytes == strlen(clone_programs[step]) && fixed.stream_mask == RUN_CLONE_STREAMS;
}

static bool finish_step(uint64_t run_id, uint8_t step) {
    uint64_t step_id = clone_step_id(run_id, step);
    if (step == CLONE_STEP_BASE && clone_bench_output(step_id, base_line) != EVTEST_OK) return false;
    if (step == CLONE_STEP_SIZE && clone_bench_output(step_id, size_line) != EVTEST_OK) return false;
    return clone_bench_exit(step_id, 0) == EVTEST_OK;
}

static bool finish_until(uint64_t run_id, uint8_t last) {
    for (uint8_t step = 0; step < last; step++) {
        if (!finish_step(run_id, step)) return false;
    }
    return true;
}

static bool asked_in_turn(uint8_t last) {
    for (uint8_t step = 0; step < last; step++) {
        if (!finish_step(RUN, step) || !step_asked((uint8_t)(step + 1u))) return false;
    }
    return true;
}

static void t_a_want_starts_the_copy(ctest_t *test) {
    const run_clone_slot *slot;
    run_wanted fixed;
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK(test, step_asked(CLONE_STEP_COPY));
    memset(&fixed, 0, sizeof fixed);
    CHECK(test, clone_bench_wanted(tails[0].bytes, tails[0].len, &fixed));
    CHECK_EQ_U64(test, fixed.run_id, 4683743612465316840u);
    CHECK_EQ_U64(test, fixed.arg_count, 0u);
    CHECK_EQ_U64(test, fixed.args_bytes, 0u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_PROC_START_WANTED), 1u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_FAILED), 0u);
    slot = clone_bench_slot(RUN);
    CHECK(test, slot != NULL);
    if (slot == NULL) return;
    CHECK_EQ_U64(test, slot->state, RUN_CLONE_SLOT_WORKING);
    CHECK_EQ_U64(test, slot->step, CLONE_STEP_COPY);
    CHECK_EQ_U64(test, slot->task_id, CLONE_BENCH_TASK);
    CHECK_EQ_U64(test, clone_bench_table()->claims, 1u);
}

static void t_each_step_follows_the_last(ctest_t *test) {
    run_container_wanted want = {.run_id = RUN, .task_id = CLONE_BENCH_TASK, .wall_limit_ms = CLONE_BENCH_WALL};
    run_clone_sized sized = {.run_id = RUN, .bytes = 1048576u};
    const run_clone_slot *slot;
    run_wanted fixed;
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK(test, asked_in_turn(CLONE_STEP_SIZE));
    CHECK_EQ_I64(test, clone_bench_output(clone_step_id(RUN, CLONE_STEP_SIZE), size_line), EVTEST_OK);
    CHECK(test, clone_bench_has(RUN_CLONE_SIZED, &sized, sizeof sized));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_SIZE), 0), EVTEST_OK);
    CHECK(test, step_asked(CLONE_STEP_GATE));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_GATE), 0), EVTEST_OK);
    CHECK(test, clone_bench_has(RUN_CONTAINER_WANTED, &want, sizeof want));
    CHECK(test, clone_bench_wanted("dockerruns/1000", 15u, &fixed));
    slot = clone_bench_slot(RUN);
    CHECK(test, slot != NULL);
    if (slot == NULL) return;
    CHECK_EQ_U64(test, slot->state, RUN_CLONE_SLOT_DONE);
    CHECK_EQ_MEM(test, slot->base, RUN_CLONE_HEX, base_line, RUN_CLONE_HEX);
    CHECK_EQ_U64(test, slot->size_bytes, 1048576u);
}

static void t_an_asked_base_is_switched_to_and_checked(ctest_t *test) {
    run_clone_failed failed = {.run_id = RUN, .task_id = CLONE_BENCH_TASK, .step = CLONE_STEP_BASE,
                               .reason = RUN_CLONE_WHY_MISMATCH};
    const run_clone_slot *slot;
    run_wanted fixed;
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, other_base), EVTEST_OK);
    CHECK(test, finish_until(RUN, CLONE_STEP_SWITCH));
    memset(&fixed, 0, sizeof fixed);
    CHECK(test, clone_bench_wanted(switch_asked, sizeof switch_asked, &fixed));
    CHECK_EQ_U64(test, fixed.arg_count, 1u);
    CHECK_EQ_U64(test, fixed.args_bytes, 41u);
    CHECK(test, finish_step(RUN, CLONE_STEP_SWITCH));
    CHECK(test, finish_step(RUN, CLONE_STEP_UNREMOTE));
    CHECK(test, finish_step(RUN, CLONE_STEP_BASE));
    CHECK(test, clone_bench_has(RUN_CLONE_FAILED, &failed, sizeof failed));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    slot = clone_bench_slot(RUN);
    CHECK(test, slot != NULL);
    if (slot == NULL) return;
    CHECK_EQ_U64(test, slot->state, RUN_CLONE_SLOT_FAILED);
    CHECK_EQ_U64(test, slot->why, RUN_CLONE_WHY_MISMATCH);
    CHECK_EQ_U64(test, slot->step, CLONE_STEP_BASE);
}

static void t_a_stop_while_cloning_fails_at_once(ctest_t *test) {
    run_clone_failed failed = {.run_id = RUN, .task_id = CLONE_BENCH_TASK, .step = CLONE_STEP_COPY,
                               .reason = RUN_CLONE_WHY_STOPPED};
    proc_kill_wanted kill = {.starts = 1u, .run_id = 4683743612465316840u, .grace_ms = RUN_CLONE_GRACE_MS,
                             .reason = PROC_KILL_CANCEL};
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_stop(RUN), EVTEST_OK);
    CHECK(test, clone_bench_has(RUN_CLONE_FAILED, &failed, sizeof failed));
    CHECK(test, clone_bench_has(RUN_PROC_KILL_WANTED, &kill, sizeof kill));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_PROC_KILL_WANTED), 1u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, clone_bench_slot(RUN) != NULL && clone_bench_slot(RUN)->why == RUN_CLONE_WHY_STOPPED);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_COPY), 0), EVTEST_OK);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, clone_bench_stop(RUN), EVTEST_OK);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_FAILED), 0u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_PROC_KILL_WANTED), 0u);
}

static bool failed_with(uint64_t run_id, uint8_t step, uint8_t reason) {
    run_clone_failed failed = {.run_id = run_id, .task_id = CLONE_BENCH_TASK, .step = step, .reason = reason};
    return clone_bench_has(RUN_CLONE_FAILED, &failed, sizeof failed);
}

static void t_a_matching_base_goes_on(ctest_t *test) {
    run_clone_based based = {.run_id = RUN};
    memcpy(based.base, base_line, RUN_CLONE_HEX);
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, base_line), EVTEST_OK);
    CHECK(test, finish_until(RUN, CLONE_STEP_BASE));
    CHECK_EQ_I64(test, clone_bench_output(clone_step_id(RUN, CLONE_STEP_BASE), base_line), EVTEST_OK);
    CHECK(test, clone_bench_has(RUN_CLONE_BASED, &based, sizeof based));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_BASE), 0), EVTEST_OK);
    CHECK(test, step_asked(CLONE_STEP_SIZE));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_FAILED), 0u);
}

static void t_a_failed_step_ends_the_clone(ctest_t *test) {
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_COPY), 128), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_COPY, RUN_CLONE_WHY_EXIT));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, clone_bench_want(OTHER, NULL), EVTEST_OK);
    CHECK(test, finish_step(OTHER, CLONE_STEP_COPY));
    CHECK_EQ_I64(test, clone_bench_end(RUN_PROC_KILLED, clone_step_id(OTHER, CLONE_STEP_SPARSE)), EVTEST_OK);
    CHECK(test, failed_with(OTHER, CLONE_STEP_SPARSE, RUN_CLONE_WHY_ENDED));
    CHECK_EQ_I64(test, clone_bench_want(THIRD, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_end(RUN_PROC_START_REFUSED, clone_step_id(THIRD, CLONE_STEP_COPY)), EVTEST_OK);
    CHECK(test, failed_with(THIRD, CLONE_STEP_COPY, RUN_CLONE_WHY_REFUSED));
    CHECK_EQ_I64(test, clone_bench_end(RUN_PROC_TIMED_OUT, clone_step_id(RUN, CLONE_STEP_COPY)), EVTEST_OK);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_FAILED), 0u);
    CHECK(test, clone_bench_slot(RUN) != NULL && clone_bench_slot(RUN)->why == RUN_CLONE_WHY_EXIT);
}

static void t_missing_output_fails_the_step(ctest_t *test) {
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK(test, finish_until(RUN, CLONE_STEP_BASE));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_BASE), 0), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_BASE, RUN_CLONE_WHY_OUTPUT));
    CHECK_EQ_I64(test, clone_bench_want(OTHER, NULL), EVTEST_OK);
    CHECK(test, finish_until(OTHER, CLONE_STEP_BASE));
    CHECK_EQ_I64(test, clone_bench_output(clone_step_id(OTHER, CLONE_STEP_BASE), "not a hash\n"), EVTEST_OK);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_BASED), 0u);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(OTHER, CLONE_STEP_BASE), 0), EVTEST_OK);
    CHECK(test, failed_with(OTHER, CLONE_STEP_BASE, RUN_CLONE_WHY_OUTPUT));
    CHECK_EQ_I64(test, clone_bench_want(THIRD, NULL), EVTEST_OK);
    CHECK(test, finish_until(THIRD, CLONE_STEP_SIZE));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(THIRD, CLONE_STEP_SIZE), 0), EVTEST_OK);
    CHECK(test, failed_with(THIRD, CLONE_STEP_SIZE, RUN_CLONE_WHY_OUTPUT));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
}

static void t_bad_and_duplicate_wants_are_refused(ctest_t *test) {
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(0u, NULL), EVTEST_OK);
    CHECK(test, failed_with(0u, CLONE_STEP_COPY, RUN_CLONE_WHY_BAD));
    CHECK_EQ_I64(test, clone_bench_want(72057594037927936u, NULL), EVTEST_OK);
    CHECK(test, failed_with(72057594037927936u, CLONE_STEP_COPY, RUN_CLONE_WHY_BAD));
    CHECK_EQ_I64(test, clone_bench_want(RUN, "0123456789ABCDEF0123456789abcdef01234567"), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_COPY, RUN_CLONE_WHY_BAD));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_COPY, RUN_CLONE_WHY_TAKEN));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, clone_bench_table()->refused, 4u);
    CHECK(test, clone_bench_slot(RUN) != NULL && clone_bench_slot(RUN)->state == RUN_CLONE_SLOT_WORKING);
}

static void t_a_restart_fails_the_working_clone(ctest_t *test) {
    CHECK(test, clone_bench_open());
    CHECK_EQ_I64(test, clone_bench_want(RUN, NULL), EVTEST_OK);
    CHECK(test, finish_step(RUN, CLONE_STEP_COPY));
    CHECK_EQ_I64(test, clone_bench_restart(), EVTEST_OK);
    CHECK(test, clone_bench_kinds(RUN_LOST) >= 1u);
    CHECK(test, failed_with(RUN, CLONE_STEP_SPARSE, RUN_CLONE_WHY_ENDED));
    CHECK(test, clone_bench_slot(RUN) != NULL && clone_bench_slot(RUN)->state == RUN_CLONE_SLOT_FAILED);
}

CTEST_SUITE("run_clone",
            {"a_want_starts_the_copy", t_a_want_starts_the_copy},
            {"each_step_follows_the_last", t_each_step_follows_the_last},
            {"an_asked_base_is_switched_to_and_checked", t_an_asked_base_is_switched_to_and_checked},
            {"a_stop_while_cloning_fails_at_once", t_a_stop_while_cloning_fails_at_once},
            {"a_matching_base_goes_on", t_a_matching_base_goes_on},
            {"a_failed_step_ends_the_clone", t_a_failed_step_ends_the_clone},
            {"missing_output_fails_the_step", t_missing_output_fails_the_step},
            {"bad_and_duplicate_wants_are_refused", t_bad_and_duplicate_wants_are_refused},
            {"a_restart_fails_the_working_clone", t_a_restart_fails_the_working_clone})
