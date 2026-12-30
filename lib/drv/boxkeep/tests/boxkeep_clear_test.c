#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxkeep/tests/keepkit.h"

enum { SHORT_WALL_MS = 1000, AFTER_KILL_MS = 2000 };

static const char end_name[] = "c1-e1-a7.end";

static keepkit_box *begin(ctest_t *test, const char *program, const char *command, uint64_t wall_ms) {
    keepkit *kit = keepkit_begin_world(program, 0);
    keepkit_clear(command);
    keepkit_wall(wall_ms);
    kit->box.there = true;
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
    return &kit->box;
}

static void expect_end(ctest_t *test, attemptfile_cause cause) {
    attemptfile_end end = {0};
    CHECK_EQ_I64(test, keepkit_live(0), BOXKEEP_ENDED);
    CHECK(test, keepkit_end(&end) && keepkit_digest_fits(&end));
    CHECK_EQ_U64(test, end.cause, cause);
    CHECK_EQ_U64(test, keepkit_now()->wrong_turns, 0);
    CHECK(test, !keepkit_box_is_there());
    CHECK_EQ_U64(test, keepkit_now()->box.strange, 0);
    CHECK_EQ_U64(test, simproc_open_fds(&keepkit_now()->world), 0);
}

static void t_no_end_before_clear_worked(ctest_t *test) {
    keepkit_box *box = begin(test, "/sim/talk", "/sim/clear", KEEPKIT_WALL_MS);
    box->fails = 3;
    while (box->clears < 4u) {
        CHECK(test, !keepkit_there(end_name));
        CHECK_EQ_I64(test, keepkit_now()->holder, 0);
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    }
    CHECK(test, !keepkit_there(end_name));
    CHECK(test, box->at_ms[1] - box->at_ms[0] >= KEEPKIT_CLEAR_AGAIN_MS && box->at_ms[1] - box->at_ms[0] < 2 * KEEPKIT_CLEAR_AGAIN_MS);
    CHECK(test, box->at_ms[2] - box->at_ms[1] >= KEEPKIT_CLEAR_RETRY_MS);
    CHECK(test, box->at_ms[3] - box->at_ms[2] >= KEEPKIT_CLEAR_RETRY_MS);
    expect_end(test, ATTEMPTFILE_CAUSE_EXIT);
    CHECK_EQ_U64(test, box->clears, 4);
}

static void t_an_exit_by_itself_needs_one_clear(ctest_t *test) {
    const char *const programs[] = {"/sim/talk", "/sim/killed", "/sim/broken"};
    for (size_t place = 0; place < sizeof programs / sizeof programs[0]; place++) {
        keepkit_box *box = begin(test, programs[place], "/sim/clear", KEEPKIT_WALL_MS);
        expect_end(test, ATTEMPTFILE_CAUSE_EXIT);
        CHECK_EQ_U64(test, box->clears, 1);
    }
}

static void t_a_box_that_appears_after_its_client_was_killed_is_cleared(ctest_t *test) {
    keepkit_box *box = begin(test, "/sim/hangs", "/sim/clear", SHORT_WALL_MS);
    box->there = false;
    box->appears_ms = KEEPKIT_START_MS + SHORT_WALL_MS + AFTER_KILL_MS;
    expect_end(test, ATTEMPTFILE_CAUSE_WALL);
    CHECK_EQ_U64(test, box->clears, 2);
    CHECK_EQ_U64(test, box->appears_ms, 0);
    CHECK(test, box->at_ms[1] - box->at_ms[0] >= KEEPKIT_CLEAR_GAP_MS);
}

static void t_a_clear_that_hangs_is_ended_and_tried_again(ctest_t *test) {
    keepkit_box *box = begin(test, "/sim/talk", "/sim/clear-hangs", KEEPKIT_WALL_MS);
    uint64_t least_ms = KEEPKIT_CLEAR_LIMIT_MS + KEEPKIT_TERM_MS + KEEPKIT_CLEAR_AGAIN_MS;
    while (box->clears < 2u && keepkit_time() < 10u * KEEPKIT_CLEAR_LIMIT_MS) {
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    }
    CHECK_EQ_U64(test, box->clears, 2);
    CHECK(test, box->at_ms[1] - box->at_ms[0] >= least_ms && box->at_ms[1] - box->at_ms[0] < least_ms + 2000u);
    CHECK(test, !keepkit_there(end_name));
}

static void t_a_clear_that_ends_after_its_limit_did_not_work(ctest_t *test) {
    keepkit_box *box = begin(test, "/sim/talk", "/sim/clear-late", KEEPKIT_WALL_MS);
    while (box->clears < 3u) {
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    }
    CHECK(test, !keepkit_there(end_name));
    CHECK(test, box->at_ms[1] - box->at_ms[0] < KEEPKIT_CLEAR_LIMIT_MS + KEEPKIT_TERM_MS);
}

static void t_without_its_folder_nothing_ran_and_nothing_is_cleared(ctest_t *test) {
    attemptfile_end end = {0};
    keepkit_box *box = &keepkit_begin_world("/sim/talk", 0)->box;
    box->command = "/sim/clear";
    keepkit_order("/work/absent", "/sim/talk");
    CHECK_EQ_I64(test, keepkit_start(0), BOXKEEP_RUNS);
    expect_end(test, ATTEMPTFILE_CAUSE_EXIT);
    CHECK(test, keepkit_end(&end) && end.code == 127);
    CHECK_EQ_U64(test, box->clears, 0);
}

static void t_a_clear_that_dies_or_is_missing_did_not_work(ctest_t *test) {
    const char *const commands[] = {"/sim/clear-dies", "/sim/absent"};
    for (size_t place = 0; place < sizeof commands / sizeof commands[0]; place++) {
        keepkit_box *box = begin(test, "/sim/talk", commands[place], KEEPKIT_WALL_MS);
        while (box->clears < 3u) {
            CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
        }
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
        CHECK(test, !keepkit_there(end_name));
    }
}

static void t_a_clear_that_cannot_be_started_is_tried_again(ctest_t *test) {
    keepkit_box *box = begin(test, "/sim/talk", "/sim/clear", KEEPKIT_WALL_MS);
    simproc_fault fault = {.call = SIMPROC_CALL_FORK, .error = EAGAIN};
    simproc_fault_arm(&keepkit_now()->world, &fault);
    expect_end(test, ATTEMPTFILE_CAUSE_EXIT);
    CHECK_EQ_U64(test, box->clears, 1);
    CHECK(test, box->at_ms[0] >= KEEPKIT_START_MS + KEEPKIT_LAST_MS + KEEPKIT_CLEAR_AGAIN_MS);
}

static void t_output_is_on_disk_while_the_box_is_cleared(ctest_t *test) {
    keepkit_box *box = begin(test, "/sim/talk", "/sim/clear", KEEPKIT_WALL_MS);
    box->fails = 1;
    while (box->clears < 1u) {
        CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    }
    CHECK(test, keepkit_holds("c1-e1-a7.out", core_str_from_cstr("first\nlast\n")));
}

static void t_a_keeper_without_its_started_clears_and_goes(ctest_t *test) {
    keepkit_box *box = begin(test, "/sim/hangs", "/sim/clear", KEEPKIT_WALL_MS);
    CHECK_EQ_I64(test, keepkit_turn(0), BOXKEEP_RUNS);
    keepkit_remove("c1-e1-a7.started");
    CHECK(test, keepkit_fault(SIMFS_FAULT_NO_SPACE, 0));
    CHECK_EQ_I64(test, keepkit_live(0), BOXKEEP_GONE);
    CHECK_EQ_U64(test, box->clears, 2);
    CHECK(test, !keepkit_box_is_there() && !keepkit_there(end_name));
    CHECK_EQ_I64(test, keepkit_now()->holder, -1);
}

CTEST_SUITE("boxkeep_clear", {"no_end_before_clear_worked", t_no_end_before_clear_worked},
            {"an_exit_by_itself_needs_one_clear", t_an_exit_by_itself_needs_one_clear},
            {"a_box_that_appears_after_its_client_was_killed_is_cleared", t_a_box_that_appears_after_its_client_was_killed_is_cleared},
            {"a_clear_that_hangs_is_ended_and_tried_again", t_a_clear_that_hangs_is_ended_and_tried_again},
            {"a_clear_that_ends_after_its_limit_did_not_work", t_a_clear_that_ends_after_its_limit_did_not_work},
            {"without_its_folder_nothing_ran_and_nothing_is_cleared", t_without_its_folder_nothing_ran_and_nothing_is_cleared},
            {"a_clear_that_dies_or_is_missing_did_not_work", t_a_clear_that_dies_or_is_missing_did_not_work},
            {"a_clear_that_cannot_be_started_is_tried_again", t_a_clear_that_cannot_be_started_is_tried_again},
            {"output_is_on_disk_while_the_box_is_cleared", t_output_is_on_disk_while_the_box_is_cleared},
            {"a_keeper_without_its_started_clears_and_goes", t_a_keeper_without_its_started_clears_and_goes})
