#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"

static starterkit *const kit = &starterkit_bench;
static char kept[STARTERKIT_TEXT];

static bool lose(const char *name) {
    char path[STARTER_PATH];
    (void)snprintf(path, sizeof path, "%s/%s", kit->folder, name);
    return unlink(path) == 0;
}

static bool ran_once(void) {
    return starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_good(kit, "good") && starterkit_runs(kit) &&
           starterkit_stop(kit);
}

static void t_a_damaged_store_starts_the_version_that_ran(ctest_t *test) {
    CHECK(test, ran_once());
    (void)snprintf(kept, sizeof kept, "%s", starterkit_read(kit, "app/versions"));
    kept[70] = kept[70] == 'x' ? 'y' : 'x';
    CHECK(test, starterkit_write(kit, "app/versions", kept));
    CHECK(test, starterkit_runs(kit) && !kit->machine.shelves[0].whole);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\ngood\n");
    CHECK_EQ_STR(test, starterkit_read(kit, "app/versions"), kept);
    CHECK(test, starterkit_stop(kit) && !starterkit_order(kit, "back"));
    CHECK_EQ_STR(test, kit->text, "refused: the store is damaged, nothing is changed\n");
    starterkit_end(kit);
}

static void t_a_damaged_store_where_nothing_ran_starts_nothing(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_write(kit, "app/versions", "x"));
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_STOPPED, STARTER_IDLE));
    CHECK(test, !kit->machine.shelves[0].whole);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "");
    CHECK_EQ_STR(test, starterkit_read(kit, "app/versions"), "x");
    starterkit_end(kit);
}

static void t_a_store_that_is_gone_is_not_a_new_one(ctest_t *test) {
    CHECK(test, ran_once() && lose("app/versions") && lose("app/journal"));
    CHECK(test, starterkit_runs(kit) && !kit->machine.shelves[0].whole);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\ngood\n");
    CHECK(test, starterkit_stop(kit) && !starterkit_good(kit, "new"));
    CHECK_EQ_STR(test, kit->text, "refused: the store is damaged, nothing is changed\n");
    starterkit_end(kit);
}

static void t_a_crash_with_a_lost_journal_changes_nothing(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_bad(kit, "bad") && lose("app/journal"));
    (void)snprintf(kept, sizeof kept, "%s", starterkit_read(kit, "app/versions"));
    CHECK(test, starterkit_open(kit) && starterkit_until_starts(kit, "bad\nbad\nbad\n"));
    CHECK_EQ_STR(test, starterkit_read(kit, "app/versions"), kept);
    CHECK(test, kit->machine.pause_ms > kit->setup.times.pause_ms);
    starterkit_end(kit);
}

static void t_a_damaged_run_file_starts_no_second_program(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_runs(kit));
    starter_close(&kit->machine);
    CHECK(test, starterkit_write(kit, "run", "starter 1\nrun x") && starterkit_open(kit));
    starterkit_turns(kit, 300);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\n");
    CHECK(test, kit->machine.state == STARTER_WAITS && !kit->machine.known);
    CHECK(test, pproc_poll_exit(&kit->machine.program.child, &(pproc_exit_t){0}) == PPROC_ARG);
    starterkit_end(kit);
}

static uint64_t runs_without_a_run_file(void) {
    if (!starterkit_begin(kit) || !starterkit_good(kit, "good") || !starterkit_runs(kit)) return 0;
    starter_close(&kit->machine);
    return lose("run") && starterkit_good(kit, "next") ? kit->machine.note.process : 0;
}

static void t_a_lost_run_file_starts_no_second_program(ctest_t *test) {
    const uint64_t first = runs_without_a_run_file();
    CHECK_EQ_STR(test, starterkit_read(kit, "run"), "");
    CHECK(test, starterkit_open(kit) && kit->machine.shelves[0].whole);
    starterkit_turns(kit, 300);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\n");
    CHECK(test, kit->machine.state == STARTER_WAITS && !kit->machine.known);
    CHECK(test, starterkit_end_process(first) && starterkit_until_starts(kit, "good\nnext\n"));
    starterkit_end(kit);
}

static void t_nothing_here_waits_for_the_first_order(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_open(kit) && starterkit_until(kit, STARTER_STOPPED, STARTER_IDLE));
    CHECK_EQ_STR(test, kit->machine.said, "there is no version here");
    CHECK(test, starterkit_stop(kit) && starterkit_good(kit, "first") && starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "first\n");
    starterkit_end(kit);
}

CTEST_SUITE("starter_store",
            {"a_damaged_store_starts_the_version_that_ran", t_a_damaged_store_starts_the_version_that_ran},
            {"a_damaged_store_where_nothing_ran_starts_nothing", t_a_damaged_store_where_nothing_ran_starts_nothing},
            {"a_store_that_is_gone_is_not_a_new_one", t_a_store_that_is_gone_is_not_a_new_one},
            {"a_crash_with_a_lost_journal_changes_nothing", t_a_crash_with_a_lost_journal_changes_nothing},
            {"a_damaged_run_file_starts_no_second_program", t_a_damaged_run_file_starts_no_second_program},
            {"a_lost_run_file_starts_no_second_program", t_a_lost_run_file_starts_no_second_program},
            {"nothing_here_waits_for_the_first_order", t_nothing_here_waits_for_the_first_order})
