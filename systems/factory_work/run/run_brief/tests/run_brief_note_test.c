#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/brief/agents.h"
#include "systems/factory_work/run/brief/issue_42.h"
#include "systems/factory_work/run/run_brief/tests/brief_bench.h"

enum { NEXT = 1100, AFTER = 1200, RUN = 1000, OTHER = 2000, THIRD = 3000, FOURTH = 4000, LATER = 5000, NOTE_FULL = RUN_NOTE_MAX, STORED = 700 };

static const char base_one[] = "fedcba9876543210fedcba9876543210fedcba98";
static const char base_two[] = "0011223344556677889900112233445566778899";
static const char note_one[] = "Keep the grey WALRUS state.";
static const char note_two[] = "Check the border PELICAN too.";
static const char rules_tail[] = "git-rulesmirrorfedcba9876543210fedcba9876543210fedcba98\0"
                                 "fedcba9876543210fedcba9876543210fedcba98";
static const char scan_tail[] = "factory-scan-textmirror"
                                "abababababababababababababababababababababababababababababababab";
static const char put_tail[] = "install-briefbriefs/1000"
                               "abababababababababababababababababababababababababababababababab";
static char full_note[NOTE_FULL + 1];

static bool begin(uint64_t run_id, const char *base, const char *note) {
    if (brief_bench_follows(run_id, base, note, strlen(note)) != EVTEST_OK) return false;
    return brief_bench_want(run_id, BRIEF_BENCH_ISSUE) == EVTEST_OK;
}

static bool finish(uint64_t run_id, uint8_t step, const void *bytes, size_t len) {
    uint64_t step_id = brief_step_id(run_id, step);
    if (brief_bench_output(step_id, bytes, len) != EVTEST_OK) return false;
    return brief_bench_exit(step_id, 0, 1u) == EVTEST_OK;
}

static bool until_store(uint64_t run_id) {
    if (!finish(run_id, BRIEF_STEP_ISSUE, brief_issue_42, brief_issue_42_len)) return false;
    return finish(run_id, BRIEF_STEP_RULES, brief_agents, brief_agents_len);
}

static bool until_scan(void) {
    if (!brief_bench_open() || !begin(RUN, base_one, note_one) || !until_store(RUN)) return false;
    return brief_bench_stored(RUN, IO_STORED_OK, STORED) == EVTEST_OK;
}

static bool failed_with(uint64_t run_id, uint8_t step, uint8_t reason) {
    run_brief_failed failed = {.run_id = run_id, .task_id = BRIEF_BENCH_TASK, .step = step, .reason = reason};
    return brief_bench_has(RUN_BRIEF_FAILED, &failed, sizeof failed);
}

static bool notes_empty(void) {
    static const run_brief_note empty[RUN_BRIEF_NOTES];
    return memcmp(brief_bench_table()->notes, empty, sizeof empty) == 0;
}

static bool nothing_goes_on(void) {
    return brief_bench_kinds(RUN_WANTED) == 0u && brief_bench_kinds(RUN_CLONE_WANTED) == 0u && notes_empty();
}

static void t_a_follow_up_is_briefed_at_its_parents_base(ctest_t *test) {
    run_wanted fixed;
    CHECK(test, brief_bench_open());
    CHECK(test, begin(RUN, base_one, note_one));
    CHECK(test, brief_bench_wanted("gh-issuegh42", 13u, &fixed));
    CHECK(test, finish(RUN, BRIEF_STEP_ISSUE, brief_issue_42, brief_issue_42_len));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, brief_bench_wanted(rules_tail, sizeof rules_tail, &fixed));
    CHECK_EQ_U64(test, fixed.run_id, brief_step_id(RUN, BRIEF_STEP_RULES));
    CHECK(test, finish(RUN, BRIEF_STEP_RULES, brief_agents, brief_agents_len));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_IO_BLOB_CLOSE), 1u);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
}

static void t_the_finished_brief_is_scanned_before_the_put(ctest_t *test) {
    run_wanted fixed;
    CHECK(test, until_scan());
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, brief_bench_wanted(scan_tail, sizeof scan_tail, &fixed));
    CHECK_EQ_U64(test, fixed.run_id, brief_step_id(RUN, BRIEF_STEP_SCAN));
    CHECK_EQ_U64(test, fixed.wall_limit_ms, RUN_BRIEF_STEP_WALL_MS);
    CHECK_EQ_U64(test, fixed.arg_count, 1u);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_SCAN), 0, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, brief_bench_wanted(put_tail, sizeof put_tail, &fixed));
    CHECK_EQ_U64(test, fixed.run_id, brief_step_id(RUN, BRIEF_STEP_PUT));
}

static void t_the_put_asks_the_clone_at_the_parents_base(ctest_t *test) {
    run_brief_ready ready = {.run_id = RUN, .task_id = BRIEF_BENCH_TASK, .bytes = STORED, .issue = BRIEF_BENCH_ISSUE};
    run_clone_wanted asked = {.run_id = RUN, .task_id = BRIEF_BENCH_TASK, .wall_limit_ms = BRIEF_BENCH_WALL};
    memset(ready.hash, BRIEF_BENCH_HASH_FILL, sizeof ready.hash);
    memcpy(ready.base, base_one, RUN_BRIEF_HEX);
    memcpy(asked.base, base_one, RUN_CLONE_HEX);
    CHECK(test, until_scan());
    CHECK(test, !notes_empty());
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_SCAN), 0, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_PUT), 0, 0u), EVTEST_OK);
    CHECK(test, brief_bench_has(RUN_BRIEF_READY, &ready, sizeof ready));
    CHECK(test, brief_bench_has(RUN_CLONE_WANTED, &asked, sizeof asked));
    CHECK(test, notes_empty());
}

static bool scan_exit(int32_t code, uint8_t reason) {
    if (!until_scan() || brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_SCAN), code, 0u) != EVTEST_OK) return false;
    return failed_with(RUN, BRIEF_STEP_SCAN, reason) && nothing_goes_on();
}

static bool scan_end(uint16_t kind, uint8_t reason) {
    if (!until_scan() || brief_bench_end(kind, brief_step_id(RUN, BRIEF_STEP_SCAN)) != EVTEST_OK) return false;
    return failed_with(RUN, BRIEF_STEP_SCAN, reason) && nothing_goes_on();
}

static void t_no_other_end_of_the_scan_goes_on(ctest_t *test) {
    CHECK(test, scan_exit(1, RUN_BRIEF_WHY_SECRET));
    CHECK(test, scan_exit(2, RUN_BRIEF_WHY_UNCHECKED));
    CHECK(test, scan_end(RUN_PROC_KILLED, RUN_BRIEF_WHY_ENDED));
    CHECK(test, scan_end(RUN_PROC_TIMED_OUT, RUN_BRIEF_WHY_ENDED));
    CHECK(test, scan_end(RUN_PROC_START_REFUSED, RUN_BRIEF_WHY_REFUSED));
}

static void t_a_stop_or_a_restart_ends_the_scan(ctest_t *test) {
    CHECK(test, until_scan());
    CHECK_EQ_I64(test, brief_bench_stop(RUN), EVTEST_OK);
    CHECK(test, failed_with(RUN, BRIEF_STEP_SCAN, RUN_BRIEF_WHY_STOPPED) && notes_empty());
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_SCAN), 0, 0u), EVTEST_OK);
    CHECK(test, nothing_goes_on());
    CHECK(test, until_scan());
    CHECK_EQ_I64(test, brief_bench_restart(), EVTEST_OK);
    CHECK(test, failed_with(RUN, BRIEF_STEP_SCAN, RUN_BRIEF_WHY_ENDED) && nothing_goes_on());
}

static bool two_more(void) {
    return begin(NEXT, base_one, "next") && begin(AFTER, base_two, "after");
}

static bool has_no_place(uint64_t run_id) {
    return begin(run_id, base_one, "one too many") && failed_with(run_id, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_FULL);
}

static void t_four_at_once_keep_their_own_notes(ctest_t *test) {
    uint16_t kind = 0;
    CHECK(test, brief_bench_open());
    CHECK(test, begin(RUN, base_one, note_one) && begin(OTHER, base_two, note_two) && two_more());
    CHECK(test, has_no_place(THIRD) && has_no_place(FOURTH));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, until_store(OTHER));
    CHECK_EQ_U64(test, brief_bench_holding("PELICAN", &kind), 1u);
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 0u);
    CHECK(test, until_store(RUN));
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 1u);
    CHECK_EQ_U64(test, kind, RUN_IO_BLOB_PART);
    CHECK_EQ_U64(test, brief_bench_holding("PELICAN", &kind), 0u);
}

static void t_a_freed_place_serves_the_next_run(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK(test, begin(RUN, base_one, note_one) && begin(OTHER, base_two, note_two) && two_more());
    CHECK(test, begin(THIRD, base_one, "third"));
    CHECK_EQ_I64(test, brief_bench_stop(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_want(THIRD, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, failed_with(THIRD, BRIEF_STEP_ISSUE, RUN_BRIEF_WHY_FULL));
    CHECK(test, begin(LATER, base_one, note_one));
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, run_brief_note_of(brief_bench_table(), LATER) != NULL);
    CHECK(test, run_brief_note_of(brief_bench_table(), OTHER) != NULL);
}

static void t_a_bad_base_fails_at_the_head(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK(test, begin(RUN, "not forty hex digits at all, but as long", note_one));
    CHECK(test, finish(RUN, BRIEF_STEP_ISSUE, brief_issue_42, brief_issue_42_len));
    CHECK(test, failed_with(RUN, BRIEF_STEP_HEAD, RUN_BRIEF_WHY_OUTPUT) && nothing_goes_on());
}

static void t_a_full_note_is_whole_in_the_brief(ctest_t *test) {
    uint16_t kind = 0;
    memset(full_note, 'n', NOTE_FULL);
    CHECK(test, brief_bench_open());
    CHECK(test, begin(RUN, base_one, full_note) && until_store(RUN));
    CHECK_EQ_U64(test, brief_bench_holding(full_note, &kind), 1u);
    CHECK_EQ_U64(test, kind, RUN_IO_BLOB_PART);
}

static void t_a_restart_keeps_the_note_for_the_brief(ctest_t *test) {
    uint16_t kind = 0;
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_follows(RUN, base_one, note_one, sizeof note_one - 1u), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_restart(), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK(test, until_store(RUN));
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 1u);
    CHECK_EQ_U64(test, kind, RUN_IO_BLOB_PART);
}

static void t_no_brief_is_written_when_its_note_is_lost(ctest_t *test) {
    CHECK(test, brief_bench_open());
    CHECK(test, begin(RUN, base_one, note_one));
    CHECK(test, finish(RUN, BRIEF_STEP_ISSUE, brief_issue_42, brief_issue_42_len));
    brief_bench_lose_notes();
    CHECK(test, finish(RUN, BRIEF_STEP_RULES, brief_agents, brief_agents_len));
    CHECK(test, failed_with(RUN, BRIEF_STEP_STORE, RUN_BRIEF_WHY_STORE) && nothing_goes_on());
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_IO_BLOB_PART) + brief_bench_kinds(RUN_IO_BLOB_CLOSE), 0u);
}

static void t_only_the_stored_brief_repeats_the_note(ctest_t *test) {
    uint16_t kind = 0;
    CHECK(test, brief_bench_open());
    CHECK_EQ_I64(test, brief_bench_follows(RUN, base_one, note_one, sizeof note_one - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 0u);
    CHECK_EQ_I64(test, brief_bench_want(RUN, BRIEF_BENCH_ISSUE), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 0u);
    CHECK(test, until_store(RUN));
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 1u);
    CHECK_EQ_U64(test, kind, RUN_IO_BLOB_PART);
    CHECK_EQ_U64(test, brief_bench_kinds(RUN_BRIEF_TITLED), 1u);
    CHECK_EQ_I64(test, brief_bench_stored(RUN, IO_STORED_OK, STORED), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 0u);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_SCAN), 0, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, brief_bench_exit(brief_step_id(RUN, BRIEF_STEP_PUT), 0, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, brief_bench_holding("WALRUS", &kind), 0u);
}

CTEST_SUITE("run_brief_note",
            {"no_brief_is_written_when_its_note_is_lost", t_no_brief_is_written_when_its_note_is_lost},
            {"only_the_stored_brief_repeats_the_note", t_only_the_stored_brief_repeats_the_note},
            {"a_follow_up_is_briefed_at_its_parents_base", t_a_follow_up_is_briefed_at_its_parents_base},
            {"the_finished_brief_is_scanned_before_the_put", t_the_finished_brief_is_scanned_before_the_put},
            {"the_put_asks_the_clone_at_the_parents_base", t_the_put_asks_the_clone_at_the_parents_base},
            {"no_other_end_of_the_scan_goes_on", t_no_other_end_of_the_scan_goes_on},
            {"a_stop_or_a_restart_ends_the_scan", t_a_stop_or_a_restart_ends_the_scan},
            {"four_at_once_keep_their_own_notes", t_four_at_once_keep_their_own_notes},
            {"a_freed_place_serves_the_next_run", t_a_freed_place_serves_the_next_run},
            {"a_bad_base_fails_at_the_head", t_a_bad_base_fails_at_the_head},
            {"a_full_note_is_whole_in_the_brief", t_a_full_note_is_whole_in_the_brief},
            {"a_restart_keeps_the_note_for_the_brief", t_a_restart_keeps_the_note_for_the_brief})
