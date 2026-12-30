#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"

enum { STREAM = 40, LEN = 300, FIRST_CASE = 100, NAME_BYTES = 2 * EXPORT_HASH_BYTES, MINUTE_MS = 60000 };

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
    return port.idle_ms(port.self);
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

static void t_a_full_list_takes_no_new_export(ctest_t *test) {
    uint32_t made;
    CHECK(test, begin_with(EXPORTS_OWED));
    CHECK(test, drops_refused(EXPORTS_OWED - 1));
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED), EXPORT_OK);
    CHECK(test, drop(EXPORTS_OWED - 1));
    made = desk_made;
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED + 1), EXPORT_DISK);
    CHECK_EQ_U64(test, desk_made, made);
    refusals = 0;
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED + 1), EXPORT_OK);
    CHECK_EQ_U64(test, desk_count().files, 2);
}

static void t_a_file_beyond_the_list_stays_owed_until_the_restart(ctest_t *test) {
    CHECK(test, begin_with(EXPORTS_OWED + 1));
    CHECK(test, drops_refused(EXPORTS_OWED + 1));
    refusals = 0;
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED + 1), EXPORT_DISK);
    CHECK_EQ_U64(test, exports_owed(&desk_driver), 1);
    CHECK(test, desk_restart());
    CHECK_EQ_U64(test, desk_count().files, 0);
    CHECK_EQ_U64(test, outcome_of_export(EXPORTS_OWED + 1), EXPORT_OK);
}

CTEST_SUITE("exports_owed",
            {"the_second_of_three_stays_and_goes_after_a_minute", t_the_second_of_three_stays_and_goes_after_a_minute},
            {"a_file_dropped_twice_is_owed_once", t_a_file_dropped_twice_is_owed_once},
            {"a_new_export_removes_first_what_is_owed", t_a_new_export_removes_first_what_is_owed},
            {"a_file_that_is_written_again_is_not_owed", t_a_file_that_is_written_again_is_not_owed},
            {"a_full_list_takes_no_new_export", t_a_full_list_takes_no_new_export},
            {"a_file_beyond_the_list_stays_owed_until_the_restart", t_a_file_beyond_the_list_stays_owed_until_the_restart})
