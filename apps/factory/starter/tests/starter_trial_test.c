#include <poll.h>
#include <signal.h>
#include <string.h>

#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"

static starterkit *const kit = &starterkit_bench;

static void t_a_version_that_crashes_in_its_trial_is_left(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_bad(kit, "bad"));
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "bad\ngood\n");
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " back done 0 "), 1);
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " it crashed in its trial\n"), 1);
    CHECK(test, kit->machine.note.backs == 1 && !kit->machine.note.proven);
    starterkit_end(kit);
}

static void t_a_version_that_never_gets_ready_is_left(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\necho slow >>\"$1/starts\"\nexec sleep 60\n"));
    kit->setup.times.ready_ms = 1500;
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "slow\ngood\n");
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " it did not get ready in time\n"), 1);
    starterkit_end(kit);
}

static void t_a_version_that_only_talks_is_left(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\ntrap '' TERM\necho loud >>\"$1/starts\"\n"
                                     "while :; do echo x >&3; done 2>/dev/null\n"));
    kit->setup.times.ready_ms = 1500;
    kit->setup.times.end_ms = 200;
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "loud\ngood\n");
    starterkit_end(kit);
}

static void t_a_long_talk_is_heard_in_turns(ctest_t *test) {
    CHECK(test, starterkit_begin(kit));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\nprintf '%30000s\\nready\\n' x >&3\necho said >>\"$1/starts\"\nexec sleep 60\n"));
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_LIVE, STARTER_RUNS));
    for (uint32_t turn = 0; turn < 4000 && starterkit_count(kit, "starts", "said") == 0; turn++) (void)poll(NULL, 0, 1);
    (void)starter_turn(&kit->machine, 0);
    CHECK(test, starter_program_peek(&kit->machine.program));
    CHECK(test, starterkit_ready(kit));
    starterkit_end(kit);
}

static void t_an_end_before_ready_is_a_crash_even_with_code_0(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\necho quick >>\"$1/starts\"\nexit 0\n"));
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "quick\ngood\n");
    starterkit_end(kit);
}

static void t_a_file_that_is_no_program_is_left(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_take(kit, "not a program"));
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " it cannot be started\n"), 1);
    CHECK_EQ_U64(test, kit->machine.note.backs, 1);
    starterkit_end(kit);
}

static void t_two_bad_versions_in_a_row(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, starterkit_bad(kit, "worse") && starterkit_bad(kit, "bad"));
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "bad\nworse\ngood\n");
    CHECK_EQ_U64(test, kit->machine.note.backs, 2);
    starterkit_end(kit);
}

static void t_two_bad_versions_and_no_good_one_is_a_clear_stop(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_bad(kit, "worse") && starterkit_bad(kit, "bad"));
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_STOPPED, STARTER_IDLE));
    CHECK_EQ_STR(test, kit->machine.said, "stopped, no version is left: there is no version before");
    starterkit_turns(kit, 300);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "bad\nworse\n");
    CHECK(test, kit->machine.state == STARTER_STOPPED);
    starterkit_end(kit);
}

static void t_at_most_three_versions_back(ctest_t *test) {
    static const char *const names[] = {"one", "two", "three", "four"};
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    for (uint32_t index = 0; index < 4; index++) CHECK(test, starterkit_bad(kit, names[index]));
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_STOPPED, STARTER_IDLE));
    starterkit_turns(kit, 300);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "four\nthree\ntwo\none\n");
    starter_close(&kit->machine);
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_STOPPED, STARTER_IDLE));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "four\nthree\ntwo\none\none\n");
    starterkit_end(kit);
}

static void t_a_damaged_file_before_is_passed_over(ctest_t *test) {
    verbook_digest digest;
    char path[STARTER_PATH] = "app/";
    core_buf_t into;
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_take(kit, "#!/bin/sh\nexit 4\n"));
    CHECK(test, starterkit_bad(kit, "bad") && starterkit_put(kit, "app", "#!/bin/sh\nexit 4\n", &digest));
    (void)core_buf_init(&into, path + 4, sizeof path - 4);
    starter_hex_put(&into, &digest);
    CHECK(test, starterkit_write(kit, path, "#!/bin/sh\nexit 5\n"));
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "bad\ngood\n");
    CHECK_EQ_U64(test, kit->machine.note.backs, 2);
    starterkit_end(kit);
}

static bool trial_passes(void) {
    for (uint32_t turn = 0; turn < 200 && kit->machine.note.proven == 0; ++turn) starterkit_turns(kit, 20);
    return kit->machine.note.proven != 0;
}

static void t_after_the_trial_a_crash_starts_the_same_version(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\necho late >>\"$1/starts\"\necho ready >&3\n"
                                     "while [ ! -e \"$1/go\" ]; do sleep 0.02; done\nrm \"$1/go\"\nexit 3\n"));
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_U64(test, kit->machine.note.proven, 0);
    kit->machine.setup.times.trial_ms = 1;
    CHECK(test, trial_passes() && starterkit_write(kit, "go", ""));
    CHECK(test, starterkit_until_starts(kit, "late\nlate\n"));
    CHECK_EQ_U64(test, kit->machine.note.backs, 0);
    starterkit_end(kit);
}

static void t_a_clean_end_by_a_person_is_not_a_crash(ctest_t *test) {
    int32_t process = 0;
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, starterkit_good(kit, "new") && starterkit_runs(kit));
    CHECK(test, pproc_int32_of(kit->machine.program.process, &process));
    CHECK(test, process > 1 && pproc_sys_libc.kill(NULL, process, SIGTERM) == 0);
    CHECK(test, starterkit_until(kit, STARTER_DONE, STARTER_IDLE));
    starter_close(&kit->machine);
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "new\nnew\n");
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " back "), 0);
    starterkit_end(kit);
}

CTEST_SUITE("starter_trial",
            {"a_version_that_crashes_in_its_trial_is_left", t_a_version_that_crashes_in_its_trial_is_left},
            {"a_version_that_never_gets_ready_is_left", t_a_version_that_never_gets_ready_is_left},
            {"a_version_that_only_talks_is_left", t_a_version_that_only_talks_is_left},
            {"a_long_talk_is_heard_in_turns", t_a_long_talk_is_heard_in_turns},
            {"an_end_before_ready_is_a_crash_even_with_code_0", t_an_end_before_ready_is_a_crash_even_with_code_0},
            {"a_file_that_is_no_program_is_left", t_a_file_that_is_no_program_is_left},
            {"two_bad_versions_in_a_row", t_two_bad_versions_in_a_row},
            {"two_bad_versions_and_no_good_one_is_a_clear_stop", t_two_bad_versions_and_no_good_one_is_a_clear_stop},
            {"at_most_three_versions_back", t_at_most_three_versions_back},
            {"a_damaged_file_before_is_passed_over", t_a_damaged_file_before_is_passed_over},
            {"after_the_trial_a_crash_starts_the_same_version", t_after_the_trial_a_crash_starts_the_same_version},
            {"a_clean_end_by_a_person_is_not_a_crash", t_a_clean_end_by_a_person_is_not_a_crash})
