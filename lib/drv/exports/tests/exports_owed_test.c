#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"

enum { STREAM = 40, NINE = 9, LEN = 300, FIRST_CASE = 100, NAME_BYTES = 2 * EXPORT_HASH_BYTES, MINUTE_MS = 60000 };

static const uint8_t BEYOND[EXPORT_HASH_BYTES] = {1};
static ports_kfs_ops_t operations;
static uint32_t passes;
static uint32_t refusals;

static ports_kfs_err_t remove_after_the_passes(void *context, core_str_t name) {
    ports_kfs_t files = simfs_port(&desk_files);
    (void)context;
    if (name.len == NAME_BYTES && passes == 0 && refusals > 0) {
        refusals--;
        return PORTS_KFS_E_IO;
    }
    if (name.len == NAME_BYTES && passes > 0) passes--;
    return files.ops->remove(files.ctx, name);
}

static bool begin_with(uint32_t exports_made) {
    desk_reset();
    passes = 0;
    refusals = 0;
    if (!desk_start()) return false;
    operations = *simfs_port(&desk_files).ops;
    operations.remove = remove_after_the_passes;
    desk_store.config.files.ops = &operations;
    for (uint32_t index = 0; index < exports_made; index++) {
        if (!desk_export(STREAM + index, FIRST_CASE + index) || desk.last.outcome != EXPORT_OK) return false;
    }
    return true;
}

static bool drop(uint32_t index) {
    uint8_t hash[EXPORT_HASH_BYTES];
    desk_hash(FIRST_CASE + index, LEN, hash);
    return desk_erase(hash);
}

static bool there(uint32_t index) {
    uint8_t hash[EXPORT_HASH_BYTES];
    desk_hash(FIRST_CASE + index, LEN, hash);
    return desk_holds(hash, FIRST_CASE + index, LEN);
}

static uint8_t outcome_of_export(uint32_t index) {
    return desk_export(STREAM + index, FIRST_CASE + index) ? desk.last.outcome : UINT8_MAX;
}

static void wait_and_turn(uint64_t millis) {
    desk_wait(millis);
    desk_turn(false);
}

static uint32_t idle(void) {
    drv port = exports_driver(&desk_driver);
    return port.ops->idle_ms(port.self);
}

static void t_the_second_of_three_stays_and_goes_after_a_minute(ctest_t *test) {
    CHECK(test, begin_with(3));
    passes = 1;
    refusals = 2;
    CHECK(test, drop(0) && drop(1));
    refusals = 0;
    CHECK(test, drop(2));
    CHECK_EQ_U64(test, desk_count().files, 1);
    CHECK_EQ_U64(test, idle(), MINUTE_MS);
    wait_and_turn(MINUTE_MS - 1);
    CHECK(test, there(1));
    refusals = 1;
    wait_and_turn(1);
    CHECK(test, there(1));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    wait_and_turn(MINUTE_MS);
    CHECK(test, !there(1));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, idle(), UINT32_MAX);
}

static void t_a_file_dropped_twice_is_owed_once(ctest_t *test) {
    CHECK(test, begin_with(1));
    refusals = 2;
    CHECK(test, drop(0) && drop(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    CHECK(test, drop(0) && !there(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
}

static void t_a_new_export_removes_first_what_is_owed(ctest_t *test) {
    CHECK(test, begin_with(1));
    refusals = 1;
    CHECK(test, drop(0) && there(0));
    CHECK_EQ_U64(test, outcome_of_export(1), EXPORT_OK);
    CHECK(test, !there(0) && there(1));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
}

static void t_a_file_that_is_written_again_is_not_owed(ctest_t *test) {
    CHECK(test, begin_with(1));
    refusals = 2;
    CHECK(test, drop(0) && there(0));
    CHECK_EQ_U64(test, outcome_of_export(0), EXPORT_OK);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    wait_and_turn(MINUTE_MS);
    CHECK(test, there(0));
}

static bool drops_refused(uint32_t count) {
    refusals = UINT32_MAX;
    for (uint32_t index = 0; index < count; index++) {
        if (!drop(index)) return false;
    }
    return exports_owed(&desk_driver) == count;
}

static bool list_filled(void) {
    uint8_t hash[EXPORT_HASH_BYTES] = {2};
    refusals = UINT32_MAX;
    for (hash[1] = 0; hash[1] < EXPORTS_OWED; hash[1]++) {
        if (!desk_erase(hash)) return false;
    }
    return exports_owed(&desk_driver) == EXPORTS_OWED;
}

static void t_nine_files_that_stay_hold_no_new_export(ctest_t *test) {
    CHECK(test, begin_with(NINE));
    CHECK(test, drops_refused(NINE));
    refusals = 0;
    CHECK(test, drop(NINE - 1));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), NINE - 1);
    CHECK_EQ_U64(test, outcome_of_export(NINE), EXPORT_OK);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, desk_count().files, 1);
}

static void t_a_full_list_takes_no_new_export(ctest_t *test) {
    uint32_t made;
    CHECK(test, begin_with(1));
    CHECK(test, list_filled());
    made = desk_made;
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED), EXPORT_DISK);
    CHECK_EQ_U64(test, desk_made, made);
    refusals = 0;
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED), EXPORT_OK);
}

static void t_a_file_beyond_the_list_waits_until_nothing_is_there(ctest_t *test) {
    CHECK(test, begin_with(0));
    CHECK(test, list_filled());
    CHECK(test, desk_erase(BEYOND));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), EXPORTS_OWED + 1);
    refusals = 0;
    wait_and_turn(MINUTE_MS);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, outcome_of_export(1), EXPORT_OK);
}

static void t_a_live_export_beside_a_file_beyond_the_list_stays(ctest_t *test) {
    CHECK(test, begin_with(1));
    CHECK(test, list_filled());
    CHECK(test, desk_erase(BEYOND));
    refusals = 0;
    wait_and_turn(MINUTE_MS);
    CHECK(test, there(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED + 1), EXPORT_DISK);
    CHECK(test, drop(0));
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED + 1), EXPORT_OK);
}

static bool started_again(void) {
    exports_config config = desk_config();
    return exports_init(&desk_driver, &config);
}

static void t_a_start_that_cannot_empty_the_directory_tries_again(ctest_t *test) {
    CHECK(test, begin_with(3));
    refusals = UINT32_MAX;
    CHECK(test, started_again());
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 3);
    CHECK_EQ_U64(test, outcome_of_export(3), EXPORT_DISK);
    CHECK_EQ_U64(test, idle(), MINUTE_MS);
    wait_and_turn(MINUTE_MS);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 3);
    refusals = 0;
    wait_and_turn(MINUTE_MS);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, desk_count().files, 0);
    CHECK_EQ_U64(test, outcome_of_export(3), EXPORT_OK);
    CHECK_EQ_U64(test, idle(), UINT32_MAX);
}

static simfs_watch owed_tap;

static void t_a_dir_fsync_failure_on_export_owes_the_file(ctest_t *test) {
    CHECK(test, begin_with(0));
    owed_tap = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .name_len = NAME_BYTES, .after = true, .fail_removes = true};
    simfs_watch_set(&desk_files, &owed_tap);
    desk_store.config.files = simfs_port(&desk_files);
    CHECK_EQ_U64(test, outcome_of_export(0), EXPORT_DISK);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    CHECK_EQ_U64(test, desk_count().files, 1);
    owed_tap.fail_removes = false;
    wait_and_turn(MINUTE_MS);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, desk_count().files, 0);
}

static void t_an_empty_uncountable_directory_is_owed(ctest_t *test) {
    CHECK(test, begin_with(0));
    owed_tap = (simfs_watch){.fail_lists = true};
    simfs_watch_set(&desk_files, &owed_tap);
    desk_store.config.files = simfs_port(&desk_files);
    CHECK(test, started_again());
    CHECK(test, desk_store.ready && desk_store.used.files == 0 && desk_store.uncounted);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    CHECK_EQ_U64(test, idle(), MINUTE_MS);
    owed_tap.fail_lists = false;
    wait_and_turn(MINUTE_MS);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, outcome_of_export(0), EXPORT_OK);
}

static void t_a_clock_at_max_does_not_spin(ctest_t *test) {
    uint64_t now;
    CHECK(test, begin_with(1));
    now = desk_driver.config.mono.ops->now_ms(desk_driver.config.mono.ctx);
    desk_wait(UINT64_MAX - now);
    refusals = UINT32_MAX;
    CHECK(test, drop(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    CHECK_EQ_U64(test, idle(), MINUTE_MS);
}

static void t_a_failed_recount_does_not_run_source_make(ctest_t *test) {
    uint32_t made;
    CHECK(test, begin_with(1));
    refusals = 1;
    CHECK(test, drop(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    owed_tap = (simfs_watch){.fail_lists = true};
    simfs_watch_set(&desk_files, &owed_tap);
    desk_store.config.files = simfs_port(&desk_files);
    desk_store.uncounted = true;
    made = desk_made;
    CHECK_EQ_U64(test, outcome_of_export(1), EXPORT_DISK);
    CHECK_EQ_U64(test, desk_made, made);
    CHECK_EQ_U64(test, owed_tap.lists, 1);
}

static void t_a_left_staging_file_whose_sweep_fails_is_owed(ctest_t *test) {
    CHECK(test, begin_with(0));
    owed_tap = (simfs_watch){.name_len = 16, .fail_removes = true};
    simfs_watch_set(&desk_files, &owed_tap);
    desk_store.config.files = simfs_port(&desk_files);
    CHECK_EQ_U64(test, outcome_of_export(0), EXPORT_OK);
    CHECK_EQ_U64(test, desk_count().stagings, 1);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    CHECK_EQ_U64(test, idle(), MINUTE_MS);
    owed_tap.fail_removes = false;
    wait_and_turn(MINUTE_MS);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, desk_count().stagings, 0);
    CHECK_EQ_U64(test, idle(), UINT32_MAX);
}

static uint64_t fake_now_ms;

static uint64_t fake_clock_now(void *context) {
    (void)context;
    return fake_now_ms;
}

static const ports_clock_ops_t fake_clock_ops = {.now_ms = fake_clock_now};

static void t_a_failed_part_write_keeps_the_previous_export(ctest_t *test) {
    CHECK(test, begin_with(1));
    owed_tap = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .name_len = 16};
    simfs_watch_set(&desk_files, &owed_tap);
    desk_store.config.files = simfs_port(&desk_files);
    CHECK_EQ_U64(test, outcome_of_export(1), EXPORT_DISK);
    CHECK(test, owed_tap.hit);
    CHECK(test, there(0));
    CHECK_EQ_U64(test, desk_count().files, 1);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    owed_tap.fail_at = 0;
    wait_and_turn(MINUTE_MS);
    CHECK(test, there(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
}

static void t_a_clock_set_back_counts_from_now(ctest_t *test) {
    CHECK(test, begin_with(1));
    fake_now_ms = 2 * MINUTE_MS;
    desk_driver.config.mono = (ports_clock_t){.ops = &fake_clock_ops};
    refusals = UINT32_MAX;
    CHECK(test, drop(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    fake_now_ms = 1000;
    desk_turn(false);
    CHECK_EQ_U64(test, idle(), MINUTE_MS);
    refusals = 0;
    fake_now_ms = 1000 + MINUTE_MS - 1;
    desk_turn(false);
    CHECK(test, there(0));
    fake_now_ms = 1000 + MINUTE_MS;
    desk_turn(false);
    CHECK(test, !there(0));
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
}

static void t_a_failed_recount_with_nothing_owed_does_not_run_source_make(ctest_t *test) {
    uint32_t made;
    CHECK(test, begin_with(0));
    owed_tap = (simfs_watch){.fail_lists = true};
    simfs_watch_set(&desk_files, &owed_tap);
    desk_store.config.files = simfs_port(&desk_files);
    desk_store.uncounted = true;
    made = desk_made;
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 0);
    CHECK_EQ_U64(test, outcome_of_export(0), EXPORT_DISK);
    CHECK_EQ_U64(test, desk_made, made);
    CHECK_EQ_U64(test, owed_tap.lists, 1);
    owed_tap.fail_lists = false;
    CHECK_EQ_U64(test, outcome_of_export(0), EXPORT_OK);
    CHECK_EQ_U64(test, desk_made, made + 1);
}

CTEST_SUITE("exports_owed",
            {"the_second_of_three_stays_and_goes_after_a_minute", t_the_second_of_three_stays_and_goes_after_a_minute},
            {"a_file_dropped_twice_is_owed_once", t_a_file_dropped_twice_is_owed_once},
            {"a_new_export_removes_first_what_is_owed", t_a_new_export_removes_first_what_is_owed},
            {"a_file_that_is_written_again_is_not_owed", t_a_file_that_is_written_again_is_not_owed},
            {"a_full_list_takes_no_new_export", t_a_full_list_takes_no_new_export},
            {"nine_files_that_stay_hold_no_new_export", t_nine_files_that_stay_hold_no_new_export},
            {"a_file_beyond_the_list_waits_until_nothing_is_there", t_a_file_beyond_the_list_waits_until_nothing_is_there},
            {"a_live_export_beside_a_file_beyond_the_list_stays", t_a_live_export_beside_a_file_beyond_the_list_stays},
            {"a_start_that_cannot_empty_the_directory_tries_again", t_a_start_that_cannot_empty_the_directory_tries_again},
            {"a_dir_fsync_failure_on_export_owes_the_file", t_a_dir_fsync_failure_on_export_owes_the_file},
            {"an_empty_uncountable_directory_is_owed", t_an_empty_uncountable_directory_is_owed},
            {"a_clock_at_max_does_not_spin", t_a_clock_at_max_does_not_spin},
            {"a_failed_recount_does_not_run_source_make", t_a_failed_recount_does_not_run_source_make},
            {"a_left_staging_file_whose_sweep_fails_is_owed", t_a_left_staging_file_whose_sweep_fails_is_owed},
            {"a_failed_part_write_keeps_the_previous_export", t_a_failed_part_write_keeps_the_previous_export},
            {"a_clock_set_back_counts_from_now", t_a_clock_set_back_counts_from_now},
            {"a_failed_recount_with_nothing_owed_does_not_run_source_make", t_a_failed_recount_with_nothing_owed_does_not_run_source_make})
