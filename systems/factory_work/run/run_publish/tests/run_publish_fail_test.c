#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_publish/tests/publish_bench.h"

enum { RUN = 1000, NO_BLOB_FILL = 0x77 };

static const char patch[] = "diff --git a/README.md b/README.md\nindex 1111111111111111111111111111111111111111.."
                            "2222222222222222222222222222222222222222 100644\n--- a/README.md\n+++ b/README.md\n"
                            "@@ -1 +1 @@\n-one\n+two\n";
static const char moved_patch[] = "diff --git a/README.md b/README.md\nindex 1111111111111111111111111111111111111111.."
                                  "2222222222222222222222222222222222222222 100644\n--- a/README.md\n+++ b/README.md\n"
                                  "@@ -9 +9 @@\n-one\n+two\n";
static const char head_line[] = "89abcdef0123456789abcdef0123456789abcdef\n";
static const char ref_line[] = "89abcdef0123456789abcdef0123456789abcdef\trefs/heads/agent/576-1000-00000000\n";
static const char two_refs[] = "89abcdef0123456789abcdef0123456789abcdef\trefs/heads/agent/576-1000-00000000\n"
                               "89abcdef0123456789abcdef0123456789abcdef\trefs/heads/agent/576-1000-00000000\n";
static const char other_ref[] = "89abcdef0123456789abcdef0123456789abcdef\trefs/heads/agent/576-1001-00000000\n";

static const uint8_t steps[] = {PUBLISH_STEP_REF, PUBLISH_STEP_COPY, PUBLISH_STEP_SWITCH, PUBLISH_STEP_APPLY,
                                PUBLISH_STEP_COMMIT, PUBLISH_STEP_HEAD, PUBLISH_STEP_DIFF, PUBLISH_STEP_PUSH,
                                PUBLISH_STEP_FIND, PUBLISH_STEP_MAKE};

static uint64_t id_of(uint8_t step) {
    return steps_id(publish_bench_seq(), (STEPS_PUBLISH_FIRST + step) & UINT8_MAX);
}

static bool failed_with(uint64_t run_id, uint8_t step, uint8_t reason) {
    run_publish_failed failed = {.run_id = run_id, .step = step, .reason = reason};
    if (publish_bench_kinds(RUN_WANTED) != 0u || publish_bench_kinds(RUN_IO_BLOB_PART) != 0u) return false;
    return publish_bench_kinds(RUN_PUBLISH_FAILED) == 1u && publish_bench_has(RUN_PUBLISH_FAILED, &failed, sizeof failed);
}

static bool order(void) {
    run_publish_wanted want;
    if (!publish_bench_open()) return false;
    want = publish_bench_order(RUN, patch);
    return publish_bench_want(&want) == EVTEST_OK;
}

static bool kept(void) {
    if (publish_bench_stored(id_of(PUBLISH_STEP_REQUEST), IO_STORED_OK, PUBLISH_BENCH_REQUEST_FILL) != EVTEST_OK) return false;
    return publish_bench_stored(id_of(PUBLISH_STEP_MESSAGE), IO_STORED_OK, PUBLISH_BENCH_MESSAGE_FILL) == EVTEST_OK;
}

static bool stored(void) {
    return kept() && publish_bench_exit(id_of(PUBLISH_STEP_SCAN), 0, 0u) == EVTEST_OK;
}

static bool said(uint8_t step, const char *text) {
    if (publish_bench_output(id_of(step), text, strlen(text)) != EVTEST_OK) return false;
    return publish_bench_exit(id_of(step), 0, 1u) == EVTEST_OK;
}

static bool pass(uint8_t step) {
    if (step == PUBLISH_STEP_HEAD) return said(step, head_line);
    if (step == PUBLISH_STEP_FIND) return said(step, "0\n");
    if (step != PUBLISH_STEP_DIFF) return publish_bench_exit(id_of(step), 0, 0u) == EVTEST_OK;
    return publish_bench_same(id_of(step)) == EVTEST_OK && publish_bench_exit(id_of(step), 0, 1u) == EVTEST_OK;
}

static bool until(uint8_t last) {
    if (!order() || !stored()) return false;
    for (size_t index = 0; index < sizeof steps && steps[index] != last; index++) {
        if (!pass(steps[index])) return false;
    }
    return publish_bench_kinds(RUN_WANTED) == 1u;
}

static bool until_there(uint8_t last) {
    static const uint8_t before[] = {PUBLISH_STEP_COPY, PUBLISH_STEP_FETCH, PUBLISH_STEP_FETCHED};
    char lines[PUBLISH_BENCH_TIP_ROOM];
    (void)publish_bench_tip(lines, head_line, publish_bench_base);
    if (!order() || !stored() || !said(PUBLISH_STEP_REF, ref_line)) return false;
    for (size_t index = 0; index < sizeof before && before[index] != last; index++) {
        if (before[index] == PUBLISH_STEP_FETCHED ? !said(PUBLISH_STEP_FETCHED, lines) : !pass(before[index])) return false;
    }
    return publish_bench_kinds(RUN_WANTED) == 1u;
}

static bool refuses_tip(const char *lines) {
    if (!until_there(PUBLISH_STEP_FETCHED) || !said(PUBLISH_STEP_FETCHED, lines)) return false;
    return failed_with(RUN, PUBLISH_STEP_FETCHED, RUN_WHY_BRANCH);
}

static void t_a_branch_on_another_commit_gets_no_request(ctest_t *test) {
    char lines[PUBLISH_BENCH_TIP_ROOM];
    char merge[PUBLISH_BENCH_TIP_ROOM + sizeof head_line];
    CHECK(test, refuses_tip(publish_bench_tip(lines, head_line, head_line)));
    CHECK(test, refuses_tip(publish_bench_tip(lines, publish_bench_base, publish_bench_base)));
    CHECK(test, refuses_tip(publish_bench_tip(lines, publish_bench_base, head_line)));
    CHECK(test, refuses_tip(head_line));
    (void)publish_bench_tip(merge, head_line, publish_bench_base);
    memcpy(merge + PUBLISH_BENCH_TIP_ROOM - 1, head_line, sizeof head_line);
    CHECK(test, refuses_tip(merge));
    CHECK(test, until_there(PUBLISH_STEP_FETCHED));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_FETCHED), 0, 0u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_FETCHED, RUN_WHY_BRANCH));
}

static void t_a_branch_with_another_change_gets_no_request(ctest_t *test) {
    CHECK(test, until_there(PUBLISH_STEP_THERE));
    CHECK(test, said(PUBLISH_STEP_THERE, moved_patch));
    CHECK(test, failed_with(RUN, PUBLISH_STEP_THERE, RUN_WHY_DIFFERENT));
    CHECK(test, until_there(PUBLISH_STEP_THERE));
    CHECK_EQ_I64(test, publish_bench_same(id_of(PUBLISH_STEP_THERE)), EVTEST_OK);
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_THERE), 0, 2u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_THERE, RUN_WHY_PIECES));
    CHECK(test, until_there(PUBLISH_STEP_FETCH));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_FETCH), 1, 0u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_FETCH, RUN_WHY_EXIT));
}

static void t_an_old_log_goes_on_without_the_comparison(ctest_t *test) {
    CHECK(test, until_there(PUBLISH_STEP_COPY));
    CHECK_EQ_U64(test, publish_bench_table()->slots[0].step, PUBLISH_STEP_COPY);
    CHECK_EQ_I64(test, publish_bench_asked(PUBLISH_STEP_FIND), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_table()->slots[0].step, PUBLISH_STEP_FIND);
}

static void t_bad_orders_are_refused(ctest_t *test) {
    run_publish_wanted want;
    CHECK(test, publish_bench_open());
    want = publish_bench_order(0u, patch);
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, failed_with(0u, 0u, RUN_WHY_BAD));
    want = publish_bench_order(RUN, patch);
    want.patch_bytes = 0;
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, failed_with(RUN, 0u, RUN_WHY_BAD));
    want = publish_bench_order(RUN, patch);
    want.base[0] = 'x';
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, failed_with(RUN, 0u, RUN_WHY_BAD));
    CHECK_EQ_U64(test, publish_bench_table()->refused, 3u);
}

static void t_the_patch_is_judged_again(ctest_t *test) {
    run_publish_wanted want;
    CHECK(test, publish_bench_open());
    want = publish_bench_order(RUN, "rm -rf\n");
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_MESSAGE, RUN_WHY_CONTENT));
    want = publish_bench_order(RUN, patch);
    want.patch_bytes++;
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_MESSAGE, RUN_WHY_CONTENT));
    memset(want.patch, NO_BLOB_FILL, sizeof want.patch);
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_MESSAGE, RUN_WHY_STORE));
    want = publish_bench_order(RUN, patch);
    want.has_report = 1;
    memset(want.report, NO_BLOB_FILL, sizeof want.report);
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_MESSAGE, RUN_WHY_STORE));
}

static bool not_scanned(const run_publish_wanted *want, const run_ledger_row *row) {
    if (publish_bench_want_as(want, row) != EVTEST_OK) return false;
    return failed_with(RUN, PUBLISH_STEP_MESSAGE, RUN_WHY_CONTENT);
}

static void t_only_the_scanned_patch_is_taken(ctest_t *test) {
    run_publish_wanted want;
    static run_ledger_row row;
    CHECK(test, publish_bench_open());
    want = publish_bench_order(RUN, patch);
    row = publish_bench_row(&want);
    row.run_id++;
    CHECK(test, not_scanned(&want, &row));
    row = publish_bench_row(&want);
    row.phase = RUN_PHASE_FAILED;
    CHECK(test, not_scanned(&want, &row));
    row = publish_bench_row(&want);
    row.verdict = RUN_PATCH_LINK;
    CHECK(test, not_scanned(&want, &row));
    row = publish_bench_row(&want);
    row.patch[0] ^= 1u;
    CHECK(test, not_scanned(&want, &row));
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_PUBLISH_FAILED), 0u);
}

static void t_only_the_scanned_report_is_taken(ctest_t *test) {
    run_publish_wanted want;
    static run_ledger_row row;
    CHECK(test, publish_bench_open());
    want = publish_bench_order(RUN, patch);
    publish_bench_report(&want, "{}");
    row = publish_bench_row(&want);
    row.report[0] ^= 1u;
    CHECK(test, not_scanned(&want, &row));
    row = publish_bench_row(&want);
    row.has_report = 0;
    CHECK(test, not_scanned(&want, &row));
    CHECK_EQ_I64(test, publish_bench_want(&want), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_PUBLISH_FAILED), 0u);
}

static void t_a_failed_store_ends_it(ctest_t *test) {
    CHECK(test, order());
    CHECK_EQ_I64(test, publish_bench_stored(id_of(PUBLISH_STEP_MESSAGE), IO_STORED_OK, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, publish_bench_stored(id_of(PUBLISH_STEP_REQUEST), IO_STORED_DISK, 1u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_REQUEST, RUN_WHY_STORE));
    CHECK_EQ_U64(test, publish_bench_table()->slots[0].state, RUN_PUBLISH_SLOT_FAILED);
    CHECK(test, order());
    CHECK_EQ_I64(test, publish_bench_restart(), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_MESSAGE, RUN_WHY_ENDED));
}

static void t_every_step_can_fail(ctest_t *test) {
    for (size_t index = 0; index < sizeof steps; index++) {
        CHECK(test, until(steps[index]));
        CHECK_EQ_I64(test, publish_bench_exit(id_of(steps[index]), 1, 0u), EVTEST_OK);
        CHECK(test, failed_with(RUN, steps[index], RUN_WHY_EXIT));
    }
}

static bool refuses_piece(const proc_output_stored *piece) {
    if (publish_bench_store(piece) != EVTEST_OK || publish_bench_kinds(RUN_PUBLISH_FOUND) != 0u) return false;
    if (publish_bench_exit(id_of(PUBLISH_STEP_DIFF), 0, 1u) != EVTEST_OK) return false;
    return failed_with(RUN, PUBLISH_STEP_DIFF, RUN_WHY_DIFFERENT);
}

static void t_only_the_whole_hash_on_stdout_counts(ctest_t *test) {
    proc_output_stored piece;
    CHECK(test, until(PUBLISH_STEP_DIFF));
    piece = publish_bench_piece(id_of(PUBLISH_STEP_DIFF));
    piece.stream = PROC_STREAM_STDERR;
    CHECK(test, refuses_piece(&piece));
    CHECK(test, until(PUBLISH_STEP_DIFF));
    piece = publish_bench_piece(id_of(PUBLISH_STEP_DIFF));
    piece.index = 1;
    CHECK(test, refuses_piece(&piece));
    CHECK(test, until(PUBLISH_STEP_DIFF));
    piece = publish_bench_piece(id_of(PUBLISH_STEP_DIFF));
    piece.hash[sizeof piece.hash - 1u] ^= 1u;
    CHECK(test, refuses_piece(&piece));
}

static void t_a_cut_or_foreign_answer_does_not_count(ctest_t *test) {
    CHECK(test, until(PUBLISH_STEP_DIFF));
    CHECK_EQ_I64(test, publish_bench_same(id_of(PUBLISH_STEP_DIFF)), EVTEST_OK);
    CHECK_EQ_I64(test, publish_bench_cut(id_of(PUBLISH_STEP_DIFF)), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_DIFF, RUN_WHY_OUTPUT));
    CHECK(test, until(PUBLISH_STEP_DIFF));
    CHECK_EQ_I64(test, publish_bench_found(PUBLISH_STEP_HEAD), EVTEST_OK);
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_DIFF), 0, 1u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_DIFF, RUN_WHY_DIFFERENT));
}

static void t_a_commit_unlike_the_shown_patch_is_not_pushed(ctest_t *test) {
    CHECK(test, until(PUBLISH_STEP_DIFF));
    CHECK(test, said(PUBLISH_STEP_DIFF, moved_patch));
    CHECK(test, failed_with(RUN, PUBLISH_STEP_DIFF, RUN_WHY_DIFFERENT));
    CHECK_EQ_U64(test, publish_bench_table()->slots[0].state, RUN_PUBLISH_SLOT_FAILED);
    CHECK(test, until(PUBLISH_STEP_DIFF));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_DIFF), 0, 0u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_DIFF, RUN_WHY_DIFFERENT));
}

static void t_a_comparison_in_two_parts_is_none(ctest_t *test) {
    CHECK(test, until(PUBLISH_STEP_DIFF));
    CHECK_EQ_I64(test, publish_bench_same(id_of(PUBLISH_STEP_DIFF)), EVTEST_OK);
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_DIFF), 0, 2u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_DIFF, RUN_WHY_PIECES));
}

static bool scan_fails(int32_t code, uint8_t reason) {
    if (!order() || !kept() || publish_bench_exit(id_of(PUBLISH_STEP_SCAN), code, 0u) != EVTEST_OK) return false;
    return failed_with(RUN, PUBLISH_STEP_SCAN, reason) && publish_bench_table()->slots[0].state == RUN_PUBLISH_SLOT_FAILED;
}

static void t_texts_with_the_key_never_leave_the_machine(ctest_t *test) {
    CHECK(test, scan_fails(1, RUN_WHY_SECRET));
    CHECK(test, scan_fails(2, RUN_WHY_UNCHECKED));
    CHECK(test, scan_fails(127, RUN_WHY_UNCHECKED));
    CHECK(test, order() && kept());
    CHECK_EQ_I64(test, publish_bench_end(RUN_PROC_TIMED_OUT, id_of(PUBLISH_STEP_SCAN)), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_SCAN, RUN_WHY_ENDED));
    CHECK(test, order() && kept());
    CHECK_EQ_I64(test, publish_bench_end(RUN_PROC_START_REFUSED, id_of(PUBLISH_STEP_SCAN)), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_SCAN, RUN_WHY_REFUSED));
}

static void t_a_scanner_that_died_by_a_signal_is_no_clean_scan(ctest_t *test) {
    CHECK(test, order() && kept());
    CHECK_EQ_I64(test, publish_bench_signaled(id_of(PUBLISH_STEP_SCAN)), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_SCAN, RUN_WHY_UNCHECKED));
}

static void t_a_push_of_an_older_build_ends_after_a_restart(ctest_t *test) {
    CHECK(test, until(PUBLISH_STEP_DIFF));
    CHECK_EQ_I64(test, publish_bench_asked(PUBLISH_STEP_PUSH), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_table()->slots[0].step, PUBLISH_STEP_PUSH);
    CHECK_EQ_I64(test, publish_bench_restart(), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_PUSH, RUN_WHY_ENDED));
}

static bool goes_on_without_a_scan(uint8_t last) {
    if (!kept() || publish_bench_asked(PUBLISH_STEP_REF) != EVTEST_OK) return false;
    if (publish_bench_table()->slots[run_publish_index(publish_bench_table(), RUN)].step != PUBLISH_STEP_REF) return false;
    for (size_t index = 0; index < sizeof steps && steps[index] != last; index++) {
        if (!pass(steps[index])) return false;
    }
    return true;
}

static uint32_t slots_taken(void) {
    uint32_t taken = 0;
    for (uint32_t index = 0; index < RUN_PUBLISH_SLOTS; index++) {
        taken += publish_bench_table()->slots[index].state == RUN_PUBLISH_SLOT_WORKING ? 1u : 0u;
    }
    return taken;
}

static void t_a_log_without_the_scan_step_frees_its_slot(ctest_t *test) {
    run_publish_wanted again;
    CHECK(test, order() && goes_on_without_a_scan(PUBLISH_STEP_PUSH));
    CHECK_EQ_U64(test, slots_taken(), 1u);
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_PUSH), 1, 0u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_PUSH, RUN_WHY_EXIT));
    CHECK_EQ_U64(test, slots_taken(), 0u);
    again = publish_bench_order(RUN, patch);
    memcpy(again.patch, publish_bench_table()->slots[0].patch, sizeof again.patch);
    CHECK_EQ_I64(test, publish_bench_want(&again), EVTEST_OK);
    CHECK(test, goes_on_without_a_scan(PUBLISH_STEP_MAKE) && slots_taken() == 1u);
    CHECK(test, said(PUBLISH_STEP_MAKE, "77\n"));
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_PUBLISHED), 1u);
    CHECK_EQ_U64(test, slots_taken(), 0u);
    CHECK_EQ_U64(test, publish_bench_table()->claims, 2u);
}

static void t_every_ending_frees_the_run(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_PROC_START_REFUSED};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        uint8_t why = kinds[index] == RUN_PROC_START_REFUSED ? RUN_WHY_REFUSED : RUN_WHY_ENDED;
        CHECK(test, until(PUBLISH_STEP_PUSH));
        CHECK_EQ_I64(test, publish_bench_end(kinds[index], id_of(PUBLISH_STEP_PUSH)), EVTEST_OK);
        CHECK(test, failed_with(RUN, PUBLISH_STEP_PUSH, why));
        CHECK_EQ_U64(test, publish_bench_table()->slots[0].state, RUN_PUBLISH_SLOT_FAILED);
    }
}

static bool answer_fails(uint8_t step, const char *text) {
    return until(step) && said(step, text) && failed_with(RUN, step, RUN_WHY_OUTPUT);
}

static void t_odd_answers_fail(ctest_t *test) {
    CHECK(test, answer_fails(PUBLISH_STEP_REF, other_ref));
    CHECK(test, answer_fails(PUBLISH_STEP_REF, two_refs));
    CHECK(test, answer_fails(PUBLISH_STEP_HEAD, "not a commit\n"));
    CHECK(test, answer_fails(PUBLISH_STEP_FIND, "x"));
    CHECK(test, answer_fails(PUBLISH_STEP_MAKE, "x"));
    CHECK(test, answer_fails(PUBLISH_STEP_MAKE, "0\n"));
    CHECK(test, until(PUBLISH_STEP_FIND));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_FIND), 0, 0u), EVTEST_OK);
    CHECK(test, failed_with(RUN, PUBLISH_STEP_FIND, RUN_WHY_OUTPUT));
}

static void t_other_steps_are_ignored(ctest_t *test) {
    CHECK(test, until(PUBLISH_STEP_APPLY));
    CHECK_EQ_I64(test, publish_bench_exit(id_of(PUBLISH_STEP_COPY), 1, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_PUBLISH_FAILED), 0u);
    CHECK_EQ_I64(test, publish_bench_exit(steps_id(publish_bench_seq(), STEPS_HARVEST), 1, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, publish_bench_kinds(RUN_PUBLISH_FAILED), 0u);
    CHECK_EQ_U64(test, publish_bench_table()->slots[0].step, PUBLISH_STEP_APPLY);
}

CTEST_SUITE("run_publish_fail",
            {"only_the_whole_hash_on_stdout_counts", t_only_the_whole_hash_on_stdout_counts},
            {"a_cut_or_foreign_answer_does_not_count", t_a_cut_or_foreign_answer_does_not_count},
            {"a_branch_on_another_commit_gets_no_request", t_a_branch_on_another_commit_gets_no_request},
            {"a_branch_with_another_change_gets_no_request", t_a_branch_with_another_change_gets_no_request},
            {"an_old_log_goes_on_without_the_comparison", t_an_old_log_goes_on_without_the_comparison},
            {"bad_orders_are_refused", t_bad_orders_are_refused},
            {"the_patch_is_judged_again", t_the_patch_is_judged_again},
            {"only_the_scanned_patch_is_taken", t_only_the_scanned_patch_is_taken},
            {"only_the_scanned_report_is_taken", t_only_the_scanned_report_is_taken},
            {"a_failed_store_ends_it", t_a_failed_store_ends_it},
            {"every_step_can_fail", t_every_step_can_fail},
            {"a_commit_unlike_the_shown_patch_is_not_pushed", t_a_commit_unlike_the_shown_patch_is_not_pushed},
            {"a_comparison_in_two_parts_is_none", t_a_comparison_in_two_parts_is_none},
            {"texts_with_the_key_never_leave_the_machine", t_texts_with_the_key_never_leave_the_machine},
            {"a_scanner_that_died_by_a_signal_is_no_clean_scan", t_a_scanner_that_died_by_a_signal_is_no_clean_scan},
            {"a_push_of_an_older_build_ends_after_a_restart", t_a_push_of_an_older_build_ends_after_a_restart},
            {"a_log_without_the_scan_step_frees_its_slot", t_a_log_without_the_scan_step_frees_its_slot},
            {"every_ending_frees_the_run", t_every_ending_frees_the_run},
            {"odd_answers_fail", t_odd_answers_fail},
            {"other_steps_are_ignored", t_other_steps_are_ignored})
