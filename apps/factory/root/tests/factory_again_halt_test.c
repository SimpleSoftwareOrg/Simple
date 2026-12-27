#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/root/tests/again_bench.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

static run_ledger_row parent;
static run_ledger_row follower;

static bool first_ready(uint8_t engine) {
    if (!again_bench_open(engine)) return false;
    if (!again_bench_says("start", AGAIN_ISSUE, "started for issue 576") || !again_bench_waited()) return false;
    parent = *again_bench_row(0);
    again_watch_cut();
    return parent.phase == RUN_PHASE_READY;
}

static bool pressed(void) {
    if (!again_bench_says("again", parent.run_id, "started for issue 576")) return false;
    follower = *again_bench_row(0);
    return follower.parent == parent.run_id;
}

static uint32_t twice(void) {
    static const char once[] = "irnbCpwsgaDA";
    uint32_t count = 0;
    for (uint32_t index = 0; once[index] != '\0'; index++) count += again_watch_count(once[index]) > 1u ? 1u : 0u;
    return count;
}

static void check_ended(ctest_t *test, uint8_t phase, const char *words) {
    CHECK_EQ_U64(test, twice() + again_bench_orphans(), 0u);
    CHECK_EQ_U64(test, again_bench_row(follower.run_id)->phase, phase);
    CHECK(test, again_bench_says("run", follower.run_id, words));
    CHECK(test, pressed() && again_bench_waited());
    CHECK_EQ_U64(test, again_bench_row(follower.run_id)->phase, RUN_PHASE_READY);
    CHECK(test, again_bench_close());
}

static void check_restart(ctest_t *test, uint8_t engine, const char *steps) {
    CHECK(test, first_ready(engine) && pressed());
    CHECK(test, again_bench_until(steps[strlen(steps) - 1u]));
    CHECK(test, again_bench_crash());
    CHECK_EQ_STR(test, again_watch_steps(), steps);
    CHECK_EQ_U64(test, again_watch_count('A'), 0u);
}

static void t_a_restart_after_the_press_repeats_nothing(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_OPENCODE) && pressed() && again_bench_crash());
    CHECK_EQ_STR(test, again_watch_steps(), "i");
    check_ended(test, RUN_PHASE_FAILED, "failed at brief (a step was ended)");
}

static void t_a_restart_while_the_rules_are_read_repeats_nothing(ctest_t *test) {
    check_restart(test, AGAIN_AGY, "ir");
    check_ended(test, RUN_PHASE_FAILED, "failed at brief (a step was ended)");
}

static void t_a_restart_during_the_scan_repeats_nothing(ctest_t *test) {
    check_restart(test, AGAIN_OPENCODE, "irn");
    check_ended(test, RUN_PHASE_FAILED, "failed at brief (a step was ended)");
}

static void t_a_restart_during_the_apply_repeats_nothing(ctest_t *test) {
    check_restart(test, AGAIN_AGY, "irnbCpwuhsga");
    check_ended(test, RUN_PHASE_FAILED, "failed at clone (a step was ended)");
}

static void t_a_restart_during_the_comparison_repeats_nothing(ctest_t *test) {
    check_restart(test, AGAIN_OPENCODE, "irnbCpwuhsgaD");
    check_ended(test, RUN_PHASE_FAILED, "failed at clone (a step was ended)");
}

static void t_a_restart_while_the_agent_works_starts_no_second_one(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_AGY) && pressed());
    CHECK(test, again_bench_until('A'));
    CHECK(test, again_bench_crash());
    CHECK_EQ_STR(test, again_watch_steps(), "irnbCpwuhsgaDAXHSG");
    check_ended(test, RUN_PHASE_READY, "restarted");
}

static void check_no_container(ctest_t *test, const char *words) {
    CHECK_EQ_U64(test, again_bench_row(follower.run_id)->phase, RUN_PHASE_FAILED);
    CHECK_EQ_U64(test, again_watch_count('A') + again_bench_orphans(), 0u);
    CHECK(test, again_bench_says("run", follower.run_id, words));
    CHECK(test, again_bench_says("run", parent.run_id, "possible now: publish"));
    CHECK(test, again_bench_stop());
}

static void check_gone(ctest_t *test) {
    CHECK(test, again_bench_refuses("again", parent.run_id, "is no longer stored, start the issue again"));
    CHECK_EQ_STR(test, again_watch_steps(), "");
    CHECK(test, again_bench_stop());
    CHECK_EQ_U64(test, again_bench_records(RUN_FOLLOWS), 0u);
}

static void t_a_patch_that_is_gone_is_told_at_once(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_OPENCODE));
    CHECK(test, again_bench_lose(again_bench_hash(parent.patch)));
    check_gone(test);
}

static void t_a_patch_with_another_byte_is_told_at_once(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_AGY));
    CHECK(test, again_bench_spoil(again_bench_hash(parent.patch)));
    check_gone(test);
}

static void t_a_patch_that_changes_after_the_press_starts_no_container(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_AGY) && pressed());
    CHECK(test, again_bench_until('b') && again_bench_spoil(again_bench_hash(parent.patch)));
    CHECK(test, again_bench_waited());
    CHECK_EQ_STR(test, again_watch_steps(), "irnbCpwuhsg");
    check_no_container(test, "failed at clone (the patch of the earlier run is no longer stored as it was, start the issue again)");
}

static void t_a_clone_with_another_patch_starts_no_container(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_OPENCODE));
    again_bench_apply_other();
    CHECK(test, pressed() && again_bench_waited());
    CHECK_EQ_STR(test, again_watch_steps(), "irnbCpwuhsgaD");
    check_no_container(test, "failed at clone (the earlier patch did not come out the same, start the issue again)");
}

static void check_scan(ctest_t *test, uint8_t engine, int32_t code, const char *words) {
    CHECK(test, first_ready(engine));
    again_bench_scan('n', code);
    CHECK(test, pressed() && again_bench_waited());
    CHECK_EQ_STR(test, again_watch_steps(), "irn");
    check_no_container(test, words);
}

static void t_a_key_in_the_note_with_opencode_ends_at_the_scan(ctest_t *test) {
    check_scan(test, AGAIN_OPENCODE, 1, "a key or a login token is in the note or in the issue; it is recorded here now, so replace it");
}

static void t_a_token_in_the_note_with_agy_ends_at_the_scan(ctest_t *test) {
    check_scan(test, AGAIN_AGY, 1, "a key or a login token is in the note or in the issue; it is recorded here now, so replace it");
}

static void t_a_note_that_cannot_be_checked_ends_at_the_scan(ctest_t *test) {
    check_scan(test, AGAIN_AGY, 2, "the brief could not be checked for keys and login tokens, try again");
}

static void t_the_fourth_try_in_a_row_is_refused(ctest_t *test) {
    CHECK(test, first_ready(AGAIN_OPENCODE));
    for (uint32_t tries = 0; tries < RUN_TRIES_MAX; tries++) {
        CHECK(test, pressed() && again_bench_waited());
        parent = *again_bench_row(follower.run_id);
    }
    again_watch_cut();
    CHECK(test, again_bench_refuses("again", parent.run_id, "is the third try in a row, start the issue again"));
    CHECK_EQ_STR(test, again_watch_steps(), "");
    CHECK(test, again_bench_close());
}

static void check_second(ctest_t *test, uint8_t engine) {
    CHECK(test, first_ready(engine) && pressed());
    CHECK(test, again_bench_until('A'));
    CHECK(test, again_bench_refuses("again", parent.run_id, "is working"));
    CHECK(test, again_bench_waited());
    CHECK_EQ_U64(test, again_watch_count('A'), 1u);
    CHECK(test, again_bench_close());
    CHECK_EQ_U64(test, again_bench_records(RUN_FOLLOWS), 1u);
}

static void t_a_second_follow_up_waits_with_one_place(ctest_t *test) {
    check_second(test, AGAIN_AGY);
}

static void t_a_second_follow_up_of_one_issue_waits_with_two_places(ctest_t *test) {
    check_second(test, AGAIN_OPENCODE);
}

CTEST_SUITE("factory_again_halt",
            {"a_restart_after_the_press_repeats_nothing", t_a_restart_after_the_press_repeats_nothing},
            {"a_restart_while_the_rules_are_read_repeats_nothing", t_a_restart_while_the_rules_are_read_repeats_nothing},
            {"a_restart_during_the_scan_repeats_nothing", t_a_restart_during_the_scan_repeats_nothing},
            {"a_restart_during_the_apply_repeats_nothing", t_a_restart_during_the_apply_repeats_nothing},
            {"a_restart_during_the_comparison_repeats_nothing", t_a_restart_during_the_comparison_repeats_nothing},
            {"a_restart_while_the_agent_works_starts_no_second_one", t_a_restart_while_the_agent_works_starts_no_second_one},
            {"a_patch_that_is_gone_is_told_at_once", t_a_patch_that_is_gone_is_told_at_once},
            {"a_patch_with_another_byte_is_told_at_once", t_a_patch_with_another_byte_is_told_at_once},
            {"a_patch_that_changes_after_the_press_starts_no_container", t_a_patch_that_changes_after_the_press_starts_no_container},
            {"a_clone_with_another_patch_starts_no_container", t_a_clone_with_another_patch_starts_no_container},
            {"a_key_in_the_note_with_opencode_ends_at_the_scan", t_a_key_in_the_note_with_opencode_ends_at_the_scan},
            {"a_token_in_the_note_with_agy_ends_at_the_scan", t_a_token_in_the_note_with_agy_ends_at_the_scan},
            {"a_note_that_cannot_be_checked_ends_at_the_scan", t_a_note_that_cannot_be_checked_ends_at_the_scan},
            {"the_fourth_try_in_a_row_is_refused", t_the_fourth_try_in_a_row_is_refused},
            {"a_second_follow_up_waits_with_one_place", t_a_second_follow_up_waits_with_one_place},
            {"a_second_follow_up_of_one_issue_waits_with_two_places", t_a_second_follow_up_of_one_issue_waits_with_two_places})
