#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_clone/tests/clone_bench.h"

enum { RUN = 1000, OTHER = 2000, THIRD = 3000 };

static const char base_line[] = "0123456789abcdef0123456789abcdef01234567\n";
static const char size_line[] = "1048576\t.\n";
static const uint8_t patch_hash[RUN_FOLLOW_HASH_BYTES] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff,
    0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10};
static const uint8_t wrong_hash[RUN_FOLLOW_HASH_BYTES] = {0x99};
static const char apply_tail[] =
    "git-followruns/1000"
    "00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210";
static const char diff_tail[] = "git-follow-diffruns/1000" "0123456789abcdef0123456789abcdef01234567";

static const char good_patch[] =
    "diff --git a/a.txt b/a.txt\n"
    "index 1111111111111111111111111111111111111111..2222222222222222222222222222222222222222 100644\n"
    "--- a/a.txt\n"
    "+++ b/a.txt\n"
    "@@ -1 +1 @@\n-old\n+new\n";

static const char *const hostile_patches[] = {
    "diff --git a/link b/link\nnew file mode 120000\n"
    "index 0000000000000000000000000000000000000000..1111111111111111111111111111111111111111\n"
    "--- /dev/null\n+++ b/link\n@@ -0,0 +1 @@\n+dir\n",
    "diff --git a/link b/link\nnew file mode 120000\n"
    "index 0000000000000000000000000000000000000000..1111111111111111111111111111111111111111\n"
    "--- /dev/null\n+++ b/link\n@@ -0,0 +1 @@\n+outside\n"
    "diff --git a/link/x b/link/x\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/../x b/../x\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/.git/config b/.git/config\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/.gitattributes b/.gitattributes\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/.gitmodules b/.gitmodules\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/sub b/sub\nnew file mode 160000\n"
    "index 0000000000000000000000000000000000000000..1111111111111111111111111111111111111111\n"
    "--- /dev/null\n+++ b/sub\n@@ -0,0 +1 @@\n+Subproject commit 1111111111111111111111111111111111111111\n",
    "diff --git a/bin.dat b/bin.dat\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..1111111111111111111111111111111111111111\n"
    "GIT binary patch\nliteral 1\nIc${MZ0000000000\n\n",
    "diff --git a/AGENTS.md b/AGENTS.md\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/sub/AGENTS.md b/sub/AGENTS.md\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/CLAUDE.md b/CLAUDE.md\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
    "diff --git a/.claude/new.txt b/.claude/new.txt\nnew file mode 100644\n"
    "index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391\n",
};

static bool step_exit(uint64_t run_id, uint8_t step) {
    uint64_t step_id = clone_step_id(run_id, step);
    if (step == CLONE_STEP_BASE && clone_bench_output(step_id, base_line) != EVTEST_OK) return false;
    if (step == CLONE_STEP_SIZE && clone_bench_output(step_id, size_line) != EVTEST_OK) return false;
    if (step == CLONE_STEP_DIFF &&
        clone_bench_output_hash(step_id, PROC_STREAM_STDOUT, 0u, patch_hash) != EVTEST_OK) return false;
    return clone_bench_exit(step_id, 0) == EVTEST_OK;
}

static bool finish_gate(uint64_t run_id, uint32_t patch_bytes, const char *blob, uint32_t blob_len) {
    if (!clone_bench_open()) return false;
    if (blob != NULL && clone_bench_blob(patch_hash, blob, blob_len) != EVTEST_OK) return false;
    if (clone_bench_follows(run_id, patch_bytes, patch_hash) != EVTEST_OK) return false;
    if (clone_bench_want(run_id, base_line) != EVTEST_OK) return false;
    for (uint8_t step = 0; step <= CLONE_STEP_GATE; step++) {
        if (!step_exit(run_id, step)) return false;
    }
    return true;
}

static bool failed_with(uint64_t run_id, uint8_t step, uint8_t reason) {
    run_clone_failed failed = {.run_id = run_id, .task_id = CLONE_BENCH_TASK, .step = step, .reason = reason};
    return clone_bench_has(RUN_CLONE_FAILED, &failed, sizeof failed);
}

static bool reach_diff(uint64_t run_id) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    if (!finish_gate(run_id, len, good_patch, len)) return false;
    return clone_bench_exit(clone_step_id(run_id, CLONE_STEP_APPLY), 0) == EVTEST_OK;
}

static void t_good_patch_runs_steps_7_and_8_then_container(ctest_t *test) {
    run_container_wanted want = {.run_id = RUN, .task_id = CLONE_BENCH_TASK, .wall_limit_ms = CLONE_BENCH_WALL};
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    run_clone_check check = {.run_id = RUN, .patch_bytes = len};
    run_wanted fixed;
    memcpy(check.patch, patch_hash, RUN_FOLLOW_HASH_BYTES);
    CHECK(test, finish_gate(RUN, len, good_patch, len));
    CHECK(test, clone_bench_has(RUN_CLONE_CHECK, &check, sizeof check));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    CHECK(test, clone_bench_wanted(apply_tail, sizeof apply_tail, &fixed));
    CHECK_EQ_U64(test, fixed.run_id, clone_step_id(RUN, CLONE_STEP_APPLY));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_APPLY), 0), EVTEST_OK);
    CHECK(test, clone_bench_wanted(diff_tail, sizeof diff_tail, &fixed));
    CHECK_EQ_U64(test, fixed.run_id, clone_step_id(RUN, CLONE_STEP_DIFF));
    CHECK_EQ_I64(test, clone_bench_output_hash(clone_step_id(RUN, CLONE_STEP_DIFF), PROC_STREAM_STDERR, 0u, wrong_hash),
                 EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_output_hash(clone_step_id(RUN, CLONE_STEP_DIFF), PROC_STREAM_STDOUT, 0u, patch_hash),
                 EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_DIFF), 0), EVTEST_OK);
    CHECK(test, clone_bench_has(RUN_CONTAINER_WANTED, &want, sizeof want));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 1u);
    CHECK_EQ_U64(test, clone_bench_slot(RUN)->state, RUN_CLONE_SLOT_DONE);
    CHECK_EQ_U64(test, clone_bench_slot(RUN)->followed, 1u);
    CHECK_EQ_U64(test, run_clone_follow_index(clone_bench_table(), RUN), RUN_CLONE_SLOTS);
}

static void t_missing_wrong_size_and_empty_patch_refuse(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    CHECK(test, finish_gate(RUN, 0u, NULL, 0u));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_CHECK), 0u);
    CHECK(test, failed_with(RUN, CLONE_STEP_APPLY, RUN_CLONE_WHY_STORE));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    CHECK(test, finish_gate(RUN, len, NULL, 0u));
    CHECK(test, failed_with(RUN, CLONE_STEP_APPLY, RUN_CLONE_WHY_STORE));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, finish_gate(RUN, len + 1u, good_patch, len));
    CHECK(test, failed_with(RUN, CLONE_STEP_APPLY, RUN_CLONE_WHY_STORE));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
}

static void t_hostile_patches_fail_before_git(ctest_t *test) {
    for (size_t index = 0; index < sizeof hostile_patches / sizeof hostile_patches[0]; index++) {
        uint32_t len = strlen(hostile_patches[index]) & UINT32_MAX;
        CHECK(test, finish_gate(RUN, len, hostile_patches[index], len));
        CHECK(test, failed_with(RUN, CLONE_STEP_APPLY, RUN_CLONE_WHY_CONTENT));
        CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
        CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    }
}

static void t_apply_exit_and_diff_failures(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    CHECK(test, finish_gate(RUN, len, good_patch, len));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_APPLY), 1), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_APPLY, RUN_CLONE_WHY_DIFFERENT));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, reach_diff(RUN));
    CHECK_EQ_I64(test, clone_bench_output_hash(clone_step_id(RUN, CLONE_STEP_DIFF), PROC_STREAM_STDOUT, 0u, wrong_hash),
                 EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_DIFF), 0), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_DIFF, RUN_CLONE_WHY_DIFFERENT));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    CHECK(test, reach_diff(RUN));
    CHECK_EQ_I64(test, clone_bench_output_hash(clone_step_id(RUN, CLONE_STEP_DIFF), PROC_STREAM_STDOUT, 0u, patch_hash),
                 EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_output_hash(clone_step_id(RUN, CLONE_STEP_DIFF), PROC_STREAM_STDOUT, 1u, wrong_hash),
                 EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_DIFF), 0), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_DIFF, RUN_CLONE_WHY_PIECES));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    CHECK(test, reach_diff(RUN));
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_DIFF), 0), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_DIFF, RUN_CLONE_WHY_DIFFERENT));
}

static void t_stop_kill_lost_and_refused_in_follow_steps(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    CHECK(test, finish_gate(RUN, len, good_patch, len));
    CHECK_EQ_I64(test, clone_bench_stop(RUN), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_APPLY, RUN_CLONE_WHY_STOPPED));
    CHECK(test, reach_diff(OTHER));
    CHECK_EQ_I64(test, clone_bench_end(RUN_PROC_KILLED, clone_step_id(OTHER, CLONE_STEP_DIFF)), EVTEST_OK);
    CHECK(test, failed_with(OTHER, CLONE_STEP_DIFF, RUN_CLONE_WHY_ENDED));
    CHECK(test, finish_gate(THIRD, len, good_patch, len));
    CHECK_EQ_I64(test, clone_bench_end(RUN_PROC_START_REFUSED, clone_step_id(THIRD, CLONE_STEP_APPLY)), EVTEST_OK);
    CHECK(test, failed_with(THIRD, CLONE_STEP_APPLY, RUN_CLONE_WHY_REFUSED));
    CHECK(test, reach_diff(RUN));
    CHECK_EQ_I64(test, clone_bench_restart(), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_DIFF, RUN_CLONE_WHY_ENDED));
}

static bool run_to_step(uint64_t run_id, uint8_t target) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    if (!clone_bench_open() || clone_bench_blob(patch_hash, good_patch, len) != EVTEST_OK) return false;
    if (clone_bench_follows(run_id, len, patch_hash) != EVTEST_OK) return false;
    if (clone_bench_want(run_id, base_line) != EVTEST_OK) return false;
    for (uint8_t step = 0; step < target; step++) {
        if (!step_exit(run_id, step)) return false;
    }
    return true;
}

static bool fill_eight(void) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    if (!clone_bench_open() || clone_bench_blob(patch_hash, good_patch, len) != EVTEST_OK) return false;
    for (uint64_t index = 0; index < RUN_CLONE_SLOTS; index++) {
        if (clone_bench_follows(RUN + index, len, patch_hash) != EVTEST_OK) return false;
    }
    return true;
}

static bool finish_full_run(uint64_t run_id) {
    for (uint8_t step = 0; step <= CLONE_STEP_DIFF; step++) {
        if (!step_exit(run_id, step)) return false;
    }
    return true;
}

static bool end_step(uint64_t run_id, uint8_t step, uint32_t mode) {
    uint64_t step_id = clone_step_id(run_id, step);
    if (mode == 0u) return step_exit(run_id, step);
    if (mode == 1u) return clone_bench_exit(step_id, 1) == EVTEST_OK;
    if (mode == 2u) return clone_bench_end(RUN_PROC_KILLED, step_id) == EVTEST_OK;
    if (mode == 3u) return clone_bench_end(RUN_PROC_TIMED_OUT, step_id) == EVTEST_OK;
    if (mode == 4u) return clone_bench_restart() == EVTEST_OK;
    if (mode == 5u) return clone_bench_end(RUN_PROC_START_REFUSED, step_id) == EVTEST_OK;
    return clone_bench_stop(run_id) == EVTEST_OK;
}

static void t_full_places_keep_all_eight_and_refuse_ninth(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    uint64_t ninth = RUN + RUN_CLONE_SLOTS;
    CHECK(test, fill_eight());
    CHECK_EQ_I64(test, clone_bench_follows(ninth, len, patch_hash), EVTEST_OK);
    CHECK_EQ_U64(test, clone_bench_table()->unplaced, ninth);
    CHECK_EQ_I64(test, clone_bench_want(ninth, base_line), EVTEST_OK);
    CHECK(test, failed_with(ninth, CLONE_STEP_COPY, RUN_CLONE_WHY_FULL));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    for (uint64_t index = 0; index < RUN_CLONE_SLOTS; index++) {
        CHECK_EQ_I64(test, clone_bench_want(RUN + index, base_line), EVTEST_OK);
        for (uint8_t step = 0; step <= CLONE_STEP_GATE; step++) CHECK(test, step_exit(RUN + index, step));
        CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_CHECK), 1u);
    }
}

static void t_two_unplaced_refused_in_either_order(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    uint64_t first = RUN + RUN_CLONE_SLOTS;
    uint64_t second = first + 1u;
    CHECK(test, fill_eight());
    CHECK_EQ_I64(test, clone_bench_follows(second, len, patch_hash), EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_follows(first, len, patch_hash), EVTEST_OK);
    CHECK_EQ_U64(test, clone_bench_table()->unplaced, second);
    CHECK_EQ_I64(test, clone_bench_want(first, base_line), EVTEST_OK);
    CHECK(test, failed_with(first, CLONE_STEP_COPY, RUN_CLONE_WHY_FULL));
    CHECK_EQ_I64(test, clone_bench_want(second, base_line), EVTEST_OK);
    CHECK(test, failed_with(second, CLONE_STEP_COPY, RUN_CLONE_WHY_FULL));
    CHECK(test, fill_eight());
    CHECK_EQ_I64(test, clone_bench_follows(first, len, patch_hash), EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_follows(second, len, patch_hash), EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_want(second, base_line), EVTEST_OK);
    CHECK(test, failed_with(second, CLONE_STEP_COPY, RUN_CLONE_WHY_FULL));
    CHECK_EQ_I64(test, clone_bench_want(first, base_line), EVTEST_OK);
    CHECK(test, failed_with(first, CLONE_STEP_COPY, RUN_CLONE_WHY_FULL));
}

static void t_place_freed_after_done(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    uint64_t next = RUN + RUN_CLONE_SLOTS;
    CHECK(test, fill_eight());
    CHECK_EQ_I64(test, clone_bench_want(RUN, base_line), EVTEST_OK);
    CHECK(test, finish_full_run(RUN));
    CHECK_EQ_U64(test, run_clone_follow_index(clone_bench_table(), RUN), RUN_CLONE_SLOTS);
    CHECK_EQ_I64(test, clone_bench_follows(next, len, patch_hash), EVTEST_OK);
    CHECK(test, run_clone_follow_index(clone_bench_table(), next) < RUN_CLONE_SLOTS);
    CHECK_EQ_I64(test, clone_bench_want(next, base_line), EVTEST_OK);
    CHECK(test, finish_full_run(next));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 1u);
}

static void t_place_freed_after_clone_failed(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    uint64_t next = RUN + RUN_CLONE_SLOTS;
    CHECK(test, fill_eight());
    CHECK_EQ_I64(test, clone_bench_want(RUN, base_line), EVTEST_OK);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_COPY), 1), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_COPY, RUN_CLONE_WHY_EXIT));
    CHECK_EQ_U64(test, run_clone_follow_index(clone_bench_table(), RUN), RUN_CLONE_SLOTS);
    CHECK_EQ_I64(test, clone_bench_follows(next, len, patch_hash), EVTEST_OK);
    CHECK(test, run_clone_follow_index(clone_bench_table(), next) < RUN_CLONE_SLOTS);
}

static void t_place_freed_after_brief_failed(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    uint64_t next = RUN + RUN_CLONE_SLOTS;
    CHECK(test, fill_eight());
    CHECK_EQ_I64(test, clone_bench_brief_failed(RUN, RUN_BRIEF_WHY_EXIT), EVTEST_OK);
    CHECK_EQ_U64(test, run_clone_follow_index(clone_bench_table(), RUN), RUN_CLONE_SLOTS);
    CHECK_EQ_I64(test, clone_bench_follows(next, len, patch_hash), EVTEST_OK);
    CHECK(test, run_clone_follow_index(clone_bench_table(), next) < RUN_CLONE_SLOTS);
}

static void t_place_freed_after_brief_stop(ctest_t *test) {
    uint32_t len = (sizeof good_patch - 1u) & UINT32_MAX;
    uint64_t next = RUN + RUN_CLONE_SLOTS;
    CHECK(test, fill_eight());
    CHECK_EQ_I64(test, clone_bench_brief_failed(RUN, RUN_BRIEF_WHY_STOPPED), EVTEST_OK);
    CHECK_EQ_U64(test, run_clone_follow_index(clone_bench_table(), RUN), RUN_CLONE_SLOTS);
    CHECK_EQ_I64(test, clone_bench_follows(next, len, patch_hash), EVTEST_OK);
    CHECK(test, run_clone_follow_index(clone_bench_table(), next) < RUN_CLONE_SLOTS);
}

static bool keeps_place(uint64_t run_id, uint8_t reason) {
    if (clone_bench_brief_failed(run_id, reason) != EVTEST_OK) return false;
    return run_clone_follow_index(clone_bench_table(), run_id) < RUN_CLONE_SLOTS;
}

static void t_a_refused_second_brief_leaves_a_run_at_work_alone(ctest_t *test) {
    CHECK(test, fill_eight());
    CHECK(test, keeps_place(RUN, RUN_BRIEF_WHY_TAKEN));
    CHECK_EQ_I64(test, clone_bench_want(RUN, base_line), EVTEST_OK);
    for (uint8_t reason = RUN_BRIEF_WHY_BAD; reason <= RUN_BRIEF_WHY_FULL; reason++) CHECK(test, keeps_place(RUN, reason));
    for (uint8_t step = 0; step <= CLONE_STEP_GATE; step++) CHECK(test, step_exit(RUN, step));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_CHECK), 1u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    CHECK(test, !keeps_place(RUN + 1u, RUN_BRIEF_WHY_BAD));
    CHECK(test, !keeps_place(RUN + 2u, RUN_BRIEF_WHY_FULL));
    CHECK(test, !keeps_place(RUN + 3u, RUN_BRIEF_WHY_REFUSED));
}

static void t_guard_every_end_of_every_step(ctest_t *test) {
    for (uint8_t step = 0; step <= CLONE_STEP_DIFF; step++) {
        for (uint32_t mode = 0; mode < 7u; mode++) {
            CHECK(test, run_to_step(RUN, step));
            CHECK(test, end_step(RUN, step, mode));
            CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED),
                         step == CLONE_STEP_DIFF && mode == 0u ? 1u : 0u);
        }
    }
}

static void t_guard_refuses_cleared_follow_place(ctest_t *test) {
    CHECK(test, run_to_step(RUN, CLONE_STEP_GATE));
    clone_bench_clear_follow(RUN);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(RUN, CLONE_STEP_GATE), 0), EVTEST_OK);
    CHECK(test, failed_with(RUN, CLONE_STEP_GATE, RUN_CLONE_WHY_DIFFERENT));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CLONE_CHECK), 0u);
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
    CHECK(test, run_to_step(OTHER, CLONE_STEP_DIFF));
    CHECK_EQ_I64(test, clone_bench_output_hash(clone_step_id(OTHER, CLONE_STEP_DIFF), PROC_STREAM_STDOUT, 0u, patch_hash),
                 EVTEST_OK);
    clone_bench_clear_follow(OTHER);
    CHECK_EQ_I64(test, clone_bench_exit(clone_step_id(OTHER, CLONE_STEP_DIFF), 0), EVTEST_OK);
    CHECK(test, failed_with(OTHER, CLONE_STEP_DIFF, RUN_CLONE_WHY_DIFFERENT));
    CHECK_EQ_U64(test, clone_bench_kinds(RUN_CONTAINER_WANTED), 0u);
}

CTEST_SUITE("run_clone_follow",
            {"good_patch_runs_steps_7_and_8_then_container", t_good_patch_runs_steps_7_and_8_then_container},
            {"missing_wrong_size_and_empty_patch_refuse", t_missing_wrong_size_and_empty_patch_refuse},
            {"hostile_patches_fail_before_git", t_hostile_patches_fail_before_git},
            {"apply_exit_and_diff_failures", t_apply_exit_and_diff_failures},
            {"stop_kill_lost_and_refused_in_follow_steps", t_stop_kill_lost_and_refused_in_follow_steps},
            {"full_places_keep_all_eight_and_refuse_ninth", t_full_places_keep_all_eight_and_refuse_ninth},
            {"two_unplaced_refused_in_either_order", t_two_unplaced_refused_in_either_order},
            {"place_freed_after_done", t_place_freed_after_done},
            {"place_freed_after_clone_failed", t_place_freed_after_clone_failed},
            {"place_freed_after_brief_failed", t_place_freed_after_brief_failed},
            {"place_freed_after_brief_stop", t_place_freed_after_brief_stop},
            {"a_refused_second_brief_leaves_a_run_at_work_alone", t_a_refused_second_brief_leaves_a_run_at_work_alone},
            {"guard_every_end_of_every_step", t_guard_every_end_of_every_step},
            {"guard_refuses_cleared_follow_place", t_guard_refuses_cleared_follow_place})
