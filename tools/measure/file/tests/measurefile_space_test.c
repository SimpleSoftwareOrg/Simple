#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/measure/file/tests/measurekit.h"

enum { TEST_STEPS = 24 };

static measurekit_run run;

static void minutes(int64_t first, int64_t count) {
    for (int64_t second = first * 60; second < (first + count) * 60; second++) {
        measurekit_second(&run, measurekit_noon() + second * MEASUREKIT_SECOND_MS);
    }
}

static void t_below_the_free_space_nothing_is_written(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    minutes(0, 1);
    measurefile_turn(&run.file, measurekit_noon() + 70 * MEASUREKIT_SECOND_MS);
    measurekit_remember();
    measurekit_free(999);
    minutes(2, 1);
    measurefile_turn(&run.file, measurekit_noon() + 190 * MEASUREKIT_SECOND_MS);
    CHECK(test, measurekit_unchanged());
    CHECK_EQ_U64(test, run.file.lost, 60);
    measurekit_free(1000);
    minutes(4, 1);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).files, 1);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).dropped, 60);
    CHECK_EQ_U64(test, run.file.lost, 60);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void t_a_full_disk_is_counted_and_leaves_no_empty_files(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    measurekit_fault(SIMFS_FAULT_NO_SPACE, 100);
    minutes(0, 2);
    measurefile_turn(&run.file, measurekit_noon() + 130 * MEASUREKIT_SECOND_MS);
    CHECK_EQ_U64(test, measurekit_names(), 0);
    CHECK_EQ_U64(test, run.file.lost, 120);
    measurekit_fault(SIMFS_FAULT_NONE, 0);
    minutes(3, 1);
    measurekit_fault(SIMFS_FAULT_NO_SPACE, 12000);
    minutes(4, 2);
    measurekit_fault(SIMFS_FAULT_NONE, 0);
    minutes(6, 1);
    measurefile_close(&run.file);
    CHECK(test, run.file.lost > 120u && run.file.lost < 240u);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).total, run.file.lost);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).dropped, run.file.lost);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).said + run.file.lost, 360);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).wrong, 0);
}

static void after_fault(ctest_t *test, simfs_fault_kind_t kind, uint64_t arg) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    minutes(57, 1);
    measurekit_fault(kind, arg);
    minutes(58, 4);
    CHECK(test, measurekit_balanced(&run, folder));
    measurekit_fault(SIMFS_FAULT_NONE, 0);
    measurefile_close(&run.file);
    measurekit_second(&run, measurekit_noon() + 70 * MEASUREKIT_MINUTE_MS);
    measurefile_close(&run.file);
    CHECK(test, measurekit_balanced(&run, folder));
    CHECK_EQ_U64(test, measurekit_read(folder, 1).dropped, run.file.lost);
}

static void t_a_fault_at_any_step_is_counted(ctest_t *test) {
    for (uint64_t step = 1; step <= TEST_STEPS; step++) {
        after_fault(test, SIMFS_FAULT_FSYNC_IO, step);
        after_fault(test, SIMFS_FAULT_CRASH, step);
        after_fault(test, SIMFS_FAULT_TORN_APPEND, step * 24u);
    }
    after_fault(test, SIMFS_FAULT_RENAME_IO, 1);
}

static void t_a_group_that_cannot_be_taken_back_leaves_no_mark(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    minutes(0, 1);
    measurekit_fault(SIMFS_FAULT_TORN_APPEND, 100);
    measurekit_refuse_truncate(true);
    minutes(1, 1);
    measurekit_refuse_truncate(false);
    minutes(2, 1);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_names(), 2);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).files, 2);
    CHECK_EQ_U64(test, run.file.lost, 10);
    CHECK(test, measurekit_balanced(&run, folder));
}

CTEST_SUITE("measurefile_space",
            {"below_the_free_space_nothing_is_written", t_below_the_free_space_nothing_is_written},
            {"a_full_disk_is_counted_and_leaves_no_empty_files", t_a_full_disk_is_counted_and_leaves_no_empty_files},
            {"a_fault_at_any_step_is_counted", t_a_fault_at_any_step_is_counted},
            {"a_group_that_cannot_be_taken_back_leaves_no_mark", t_a_group_that_cannot_be_taken_back_leaves_no_mark})
