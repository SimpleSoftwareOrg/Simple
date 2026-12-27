#include <signal.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lib/drv/boxrun/boxrun.h"
#include "lib/drv/boxrun/tests/runkit.h"

enum { KILLS = 20, MOST_KILLS = 80, KILL_STEP_US = 1000, OWNER_ONLY = 0700, DECIMAL = 10 };

static void t_the_keeper_outlives_its_caller(ctest_t *test) {
    int32_t code = -1;
    attemptfile_end end = {0};
    pid_t caller;
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "sleep 0.5; echo done; exit 7");
    caller = runkit_caller("start", "c1-e1-a1", &code);
    CHECK_EQ_I64(test, code, BOXRUN_OK);
    CHECK(test, runkit_there("c1-e1-a1.started") && !runkit_there("c1-e1-a1.end"));
    CHECK_EQ_I64(test, runkit_kill(-caller, SIGKILL), 0);
    CHECK(test, runkit_end("c1-e1-a1", &end));
    CHECK_EQ_I64(test, end.code, 7);
    CHECK_EQ_U64(test, end.cause, ATTEMPTFILE_CAUSE_EXIT);
    CHECK_EQ_STR(test, runkit_read("c1-e1-a1.out"), "done\n");
    runkit_finish(test);
}

static bool killed_after(ctest_t *test, uint32_t microseconds, const char *word, const char *started) {
    attemptfile_end end = {0};
    pid_t caller;
    runkit_order(test, word, "exit 3");
    caller = runkit_caller("start", word, NULL);
    runkit_pause(microseconds);
    CHECK_EQ_I64(test, runkit_kill(-caller, SIGKILL), 0);
    CHECK(test, runkit_all_gone());
    CHECK(test, !runkit_there(started) || (runkit_end(word, &end) && end.code == 3));
    return runkit_there(started);
}

static void t_a_caller_killed_before_the_answer_leaves_a_start_or_nothing(ctest_t *test) {
    static char word[] = "c1-e1-a10";
    static char started[] = "c1-e1-a10.started";
    int32_t starts = 0;
    int32_t place = 0;
    (void)runkit_begin(test);
    while (place < KILLS || (place < MOST_KILLS && (starts == 0 || starts == place))) {
        word[7] = started[7] = (char)('1' + place / DECIMAL);
        word[8] = started[8] = (char)('0' + place % DECIMAL);
        starts += killed_after(test, (uint32_t)(place % KILLS) * KILL_STEP_US * (uint32_t)(1 + place / KILLS), word, started) ? 1 : 0;
        place++;
    }
    CHECK(test, starts > 0 && starts < place);
    runkit_finish(test);
}

static void t_a_child_that_dies_before_its_answer_is_no_answer(ctest_t *test) {
    int32_t status = 0;
    pid_t caller;
    pid_t keeper;
    (void)runkit_begin(test);
    CHECK_EQ_I64(test, mkfifo(runkit_path("c1-e1-a1.spec"), OWNER_ONLY), 0);
    caller = fork();
    if (caller == 0) {
        _exit(runkit_run("start", "c1-e1-a1"));
    }
    keeper = runkit_child_of(caller);
    CHECK(test, keeper > 1 && runkit_kill(keeper, SIGKILL) == 0);
    CHECK_EQ_I64(test, waitpid(caller, &status, 0), caller);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == BOXRUN_NO_ANSWER);
    CHECK(test, !runkit_there("c1-e1-a1.started"));
    runkit_finish(test);
}

static void t_a_free_lock_means_no_keeper(ctest_t *test) {
    pid_t keeper;
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "sleep 3.5 & echo $PPID > keeper; wait");
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_OK);
    CHECK(test, runkit_wait_for("keeper"));
    keeper = (pid_t)strtol(runkit_read("keeper"), NULL, DECIMAL);
    CHECK(test, keeper > 1 && !runkit_lock_is_free("c1-e1-a1"));
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_REFUSED + 4);
    CHECK_EQ_I64(test, runkit_kill(keeper, SIGKILL), 0);
    CHECK_EQ_I64(test, waitpid(keeper, NULL, 0), keeper);
    CHECK(test, runkit_lock_is_free("c1-e1-a1") && !runkit_there("c1-e1-a1.end"));
    runkit_finish(test);
}

static void t_a_box_whose_keeper_was_killed_ends_and_is_settled(ctest_t *test) {
    attemptfile_end end = {0};
    pid_t keeper;
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "setsid timeout 1 sleep 60 & echo $PPID > keeper; wait");
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_OK);
    CHECK(test, runkit_wait_for("keeper"));
    keeper = (pid_t)strtol(runkit_read("keeper"), NULL, DECIMAL);
    CHECK(test, keeper > 1 && runkit_kill(keeper, SIGKILL) == 0);
    CHECK(test, runkit_all_gone());
    CHECK_EQ_I64(test, runkit_call("settle", "c1-e1-a1"), BOXRUN_OK);
    CHECK(test, runkit_end("c1-e1-a1", &end));
    CHECK_EQ_U64(test, end.cause, ATTEMPTFILE_CAUSE_LOST);
    CHECK(test, runkit_all_gone() && runkit_lock_is_free("c1-e1-a1"));
    CHECK(test, runkit_call("settle", "c1-e1-a1") > BOXRUN_REFUSED);
    runkit_finish(test);
}

static void t_a_keeper_without_its_folder_ends(ctest_t *test) {
    static const char *const names[] = {"c1-e1-a1.spec", "c1-e1-a1.order", "c1-e1-a1.started", "c1-e1-a1.hold", "c1-e1-a1.out", "c1-e1-a1.err"};
    const runkit *kit = runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "while :; do echo more; sleep 0.1; done");
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_OK);
    for (size_t place = 0; place < sizeof names / sizeof names[0]; place++) {
        runkit_remove(names[place]);
    }
    while (rmdir(kit->folder) != 0 && runkit_there("c1-e1-a1.out")) {
        runkit_remove("c1-e1-a1.out");
    }
    runkit_finish(test);
    CHECK(test, !runkit_there("."));
}

CTEST_SUITE("boxrun_life", {"the_keeper_outlives_its_caller", t_the_keeper_outlives_its_caller},
            {"a_caller_killed_before_the_answer_leaves_a_start_or_nothing", t_a_caller_killed_before_the_answer_leaves_a_start_or_nothing},
            {"a_child_that_dies_before_its_answer_is_no_answer", t_a_child_that_dies_before_its_answer_is_no_answer},
            {"a_free_lock_means_no_keeper", t_a_free_lock_means_no_keeper},
            {"a_box_whose_keeper_was_killed_ends_and_is_settled", t_a_box_whose_keeper_was_killed_ends_and_is_settled},
            {"a_keeper_without_its_folder_ends", t_a_keeper_without_its_folder_ends})
