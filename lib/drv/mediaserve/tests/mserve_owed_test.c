#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { PARTS = 3, LAST_BYTES = 100, BIG = 2 * UPLOAD_PART_BYTES + LAST_BYTES, TURNS = 12, SMALL = 300, OTHER_UPLOAD = 900 };
enum { MINUTE_MS = 60000, HOUR_MS = 3600000, SOON_MS = 5000 };

static upload_hash hashes[PARTS];
static ports_kfs_ops_t operations;
static bool refusing;

static ports_kfs_err_t remove_but_the_second(void *context, core_str_t name) {
    (void)context;
    if (refusing && memcmp(name.ptr, mediakit_hash_name(hashes[1].hash).ptr, name.len) == 0) return PORTS_KFS_E_IO;
    return mediakit_files().ops->remove(mediakit_files().ctx, name);
}

static void in_order(uint32_t left, uint32_t right) {
    upload_hash hash = hashes[left];
    if (memcmp(hash.hash, hashes[right].hash, UPLOAD_HASH_BYTES) < 0) return;
    hashes[left] = hashes[right];
    hashes[right] = hash;
}

static bool start(void) {
    if (!porter_start()) return false;
    operations = *mediakit_files().ops;
    operations.remove = remove_but_the_second;
    mediakit_store.config.files.ops = &operations;
    refusing = true;
    return true;
}

static uint32_t files_there(void) {
    uint32_t there = 0;
    for (uint32_t part = 0; part < PARTS; part++) {
        if (mediakit_exists(mediakit_hash_name(hashes[part].hash))) there |= 1u << part;
    }
    return there;
}

static bool owes_the_second(uint64_t after_ms) {
    porter_wait(after_ms);
    return porter_settle(TURNS) && files_there() == 2u && mserve_owed(&porter_driver) == 1;
}

static bool owes_nothing(uint64_t after_ms) {
    porter_wait(after_ms);
    return porter_settle(TURNS) && files_there() == 0 && mserve_owed(&porter_driver) == 0;
}

static uint32_t loaded(void) {
    uint32_t upload = porter_loaded(BIG, 1);
    for (uint32_t part = 0; part < PARTS; part++) {
        size_t len = part + 1u < PARTS ? UPLOAD_PART_BYTES : LAST_BYTES;
        mediakit_digest(porter_content + (size_t)part * UPLOAD_PART_BYTES, len, hashes[part].hash);
    }
    return upload;
}

static uint32_t uploaded(void) {
    return porter_status(porter_settle_one(porter_done(loaded())));
}

static void t_a_file_of_a_refused_upload_that_stays_goes_after_a_minute(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    CHECK(test, start());
    porter_mind = PORTER_REFUSES_RECORD;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_CONFLICT);
    CHECK(test, owes_the_second(0));
    CHECK(test, port.ops->idle_ms(port.self) > 0);
    CHECK(test, owes_the_second(MINUTE_MS));
    refusing = false;
    CHECK(test, owes_the_second(MINUTE_MS - SOON_MS));
    CHECK(test, owes_nothing(SOON_MS));
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].stage, MBOOK_STAGE_FREE);
}

static void t_a_waiting_file_holds_no_other_upload(ctest_t *test) {
    CHECK(test, start());
    porter_mind = PORTER_REFUSES_RECORD;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_CONFLICT);
    CHECK(test, owes_the_second(0));
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_CONFLICT);
    CHECK(test, owes_the_second(0));
    CHECK_EQ_U64(test, porter_driver.uploads.rows[1].stage, MBOOK_STAGE_FREE);
    porter_mind = PORTER_AGREES;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_OK);
}

static uint64_t promised(void) {
    uint64_t bytes = 0;
    for (uint32_t index = 0; index < MEDIA_OPENS_MAX; index++) bytes += mediakit_store.promised[index].bytes;
    return bytes;
}

static bool holds_nothing(uint32_t row) {
    return porter_driver.uploads.rows[row].stage == MBOOK_STAGE_FREE && promised() == 0 && mediakit_count().stagings == 0;
}

static void t_an_owed_file_keeps_no_part_and_no_room(ctest_t *test) {
    uint32_t upload;
    CHECK(test, start());
    upload = loaded();
    CHECK(test, mediakit_fault(SIMFS_FAULT_RENAME_IO, PARTS));
    CHECK(test, porter_status(porter_settle_one(porter_done(upload))) != MEDIA_STATUS_OK);
    CHECK(test, owes_the_second(0));
    CHECK(test, holds_nothing(0));
    CHECK_EQ_U64(test, porter_status(porter_open(SMALL)), MEDIA_STATUS_OK);
}

static void t_a_full_list_keeps_the_place_but_no_part_and_no_room(ctest_t *test) {
    const drv port = mserve_driver(&porter_driver);
    uint32_t upload;
    CHECK(test, start());
    upload = loaded();
    porter_driver.owed_count = MSERVE_OWED;
    porter_driver.owed_at_ms = porter_driver.config.mono.ops->now_ms(porter_driver.config.mono.ctx);
    porter_driver.owed_armed = true;
    CHECK(test, mediakit_fault(SIMFS_FAULT_RENAME_IO, PARTS));
    CHECK(test, porter_status(porter_settle_one(porter_done(upload))) != MEDIA_STATUS_OK);
    CHECK(test, owes_the_second(0));
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].stage, MBOOK_STAGE_CLEARING);
    CHECK_EQ_U64(test, promised() + mediakit_count().stagings, 0);
    CHECK(test, port.ops->rests(port.self));
    porter_driver.owed_count = 0;
    CHECK(test, owes_the_second(MINUTE_MS));
    CHECK(test, holds_nothing(0));
}

static void another_holds_the_same(mbook_stage stage) {
    mbook_upload *row = &porter_driver.uploads.rows[1];
    mserve_job *job = &porter_driver.jobs[1];
    memset(row, 0, sizeof *row);
    memset(job, 0, sizeof *job);
    row->upload = OTHER_UPLOAD;
    row->since_ms = UINT64_MAX;
    row->stage = stage;
    job->finish.stored = PARTS;
    for (uint32_t part = 0; part < PARTS; part++) memcpy(job->stored.parts[part], hashes[part].hash, UPLOAD_HASH_BYTES);
}

static void t_a_file_another_upload_held_goes_when_that_one_is_refused_too(ctest_t *test) {
    uint32_t upload;
    CHECK(test, start());
    refusing = false;
    porter_mind = PORTER_REFUSES_RECORD;
    upload = loaded();
    another_holds_the_same(MBOOK_STAGE_WAITING);
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(upload))), MEDIA_STATUS_CONFLICT);
    porter_wait(MINUTE_MS);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, files_there(), 7);
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
    another_holds_the_same(MBOOK_STAGE_CLEARING);
    CHECK(test, owes_nothing(MINUTE_MS));
}

static uint32_t erased_all(const void *context, const unsigned char *hash) {
    (void)context;
    for (uint32_t part = 0; part < PARTS; part++) {
        if (memcmp(hashes[part].hash, hash, UPLOAD_HASH_BYTES) == 0) return MSERVE_FATE_ERASED;
    }
    return MSERVE_FATE_UNKNOWN;
}

static bool erase_all(void) {
    mserve_config config = porter_config();
    in_order(0, 1);
    in_order(1, 2);
    in_order(0, 1);
    config.fate.look = erased_all;
    return mserve_init(&porter_driver, &config);
}

static void t_an_erased_file_that_stays_goes_after_an_hour(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, files_there(), 7);
    CHECK(test, erase_all());
    CHECK(test, owes_the_second(0));
    CHECK(test, owes_the_second(HOUR_MS));
    refusing = false;
    CHECK(test, owes_the_second(HOUR_MS - SOON_MS));
    CHECK(test, owes_nothing(SOON_MS));
}

static void t_a_sweep_that_is_asked_for_does_not_forget_what_is_owed(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_OK);
    CHECK(test, erase_all());
    CHECK(test, owes_the_second(0));
    CHECK(test, porter_sweep_push(evhost_starts(&porter_host)) && porter_run());
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 1);
    refusing = false;
    CHECK(test, owes_nothing(0));
}

static void t_a_store_that_never_opened_owes_no_file(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, erase_all());
    mediakit_store.ready = false;
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
    CHECK(test, !porter_driver.reap.running);
}

static void t_a_listing_that_fails_is_no_file_and_is_done_again(ctest_t *test) {
    CHECK(test, start());
    refusing = false;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_OK);
    CHECK(test, erase_all());
    CHECK(test, mediakit_fault(SIMFS_FAULT_DIE, 1));
    CHECK(test, simfs_append_sync(&mediakit_fs, core_str_from_cstr("last"), "x", 1) != PORTS_KFS_OK);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
    CHECK(test, simfs_revive(&mediakit_fs));
    CHECK_EQ_U64(test, files_there(), 7);
    CHECK(test, owes_nothing(HOUR_MS));
}

static simfs_watch owed_tap;
static uint32_t unknown_to_erased;

static uint32_t changing_fate(const void *context, const unsigned char *hash) {
    (void)context;
    if (unknown_to_erased != 0 && memcmp(hashes[0].hash, hash, UPLOAD_HASH_BYTES) == 0) return unknown_to_erased;
    return MSERVE_FATE_UNKNOWN;
}

static void t_an_evhost_restart_keeps_owed_and_clearing_files(ctest_t *test) {
    drv_turn restart_turn = {.starts = 0, .accept = true};
    CHECK(test, start());
    porter_mind = PORTER_REFUSES_RECORD;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_CONFLICT);
    CHECK(test, owes_the_second(0));
    porter_driver.uploads.rows[1].stage = MBOOK_STAGE_CLEARING;
    porter_driver.uploads.rows[1].upload = OTHER_UPLOAD;
    porter_driver.jobs[1].finish.stored = 1;
    porter_driver.jobs[1].stored.added = 1;
    porter_driver.jobs[1].wait = 2;
    memcpy(porter_driver.jobs[1].stored.parts[0], hashes[0].hash, UPLOAD_HASH_BYTES);
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 2);
    restart_turn.starts = evhost_starts(&porter_host) + 1u;
    porter_turn_as(&restart_turn);
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 2);
    refusing = false;
    CHECK(test, owes_nothing(MINUTE_MS));
}

static void t_an_unknown_file_is_asked_again_after_restart(ctest_t *test) {
    mserve_config config;
    CHECK(test, start());
    refusing = false;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_OK);
    unknown_to_erased = MSERVE_FATE_UNKNOWN;
    config = porter_config();
    config.fate.look = changing_fate;
    CHECK(test, mserve_init(&porter_driver, &config));
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, files_there(), 7);
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
    unknown_to_erased = MSERVE_FATE_ERASED;
    porter_wait(HOUR_MS);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, files_there(), 6);
}

static void t_many_failing_owed_files_list_once_per_minute(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    uint32_t zero_waits = 0;
    CHECK(test, start());
    CHECK(test, porter_settle(TURNS));
    owed_tap = (simfs_watch){.fail_removes = true};
    simfs_watch_set(&mediakit_fs, &owed_tap);
    mediakit_store.config.files = mediakit_files();
    for (uint32_t index = 0; index < MSERVE_OWED; index++) {
        memset(porter_driver.owed[index].hash, 0x42, UPLOAD_HASH_BYTES);
        porter_driver.owed[index].hash[0] = (unsigned char)index;
        porter_driver.owed[index].failed = true;
    }
    porter_driver.owed_count = MSERVE_OWED;
    porter_driver.owed_at_ms = porter_driver.config.mono.ops->now_ms(porter_driver.config.mono.ctx);
    porter_driver.owed_armed = true;
    porter_wait(MINUTE_MS);
    porter_turn();
    while (port.ops->idle_ms(port.self) == 0 && zero_waits < 300) {
        zero_waits++;
        porter_turn();
    }
    CHECK_EQ_U64(test, zero_waits, 0);
    CHECK_EQ_U64(test, owed_tap.removes, MSERVE_OWED);
    CHECK_EQ_U64(test, owed_tap.lists, 1);
    owed_tap.fail_removes = false;
}

static void t_held_files_with_a_full_list_owe_nothing(ctest_t *test) {
    CHECK(test, start());
    for (uint32_t index = 0; index < MSERVE_OWED; index++) porter_driver.owed[index].failed = false;
    porter_driver.owed_count = MSERVE_OWED;
    porter_driver.uploads.rows[0].stage = MBOOK_STAGE_CLEARING;
    porter_driver.jobs[0].wait = 1;
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
}

static void t_a_clock_at_max_does_not_spin(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    uint64_t now;
    CHECK(test, start());
    porter_mind = PORTER_REFUSES_RECORD;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_CONFLICT);
    CHECK(test, owes_the_second(0));
    now = porter_driver.config.mono.ops->now_ms(porter_driver.config.mono.ctx);
    porter_wait(UINT64_MAX - now);
    CHECK(test, owes_the_second(0));
    CHECK(test, port.ops->idle_ms(port.self) > 0);
}

static void arm_owed_at_now(void) {
    porter_driver.owed_at_ms = porter_driver.config.mono.ops->now_ms(porter_driver.config.mono.ctx);
    porter_driver.owed_armed = true;
}

static void t_an_owed_file_and_hourly_pass_do_not_move_each_other(ctest_t *test) {
    CHECK(test, start());
    refusing = false;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_OK);
    CHECK(test, porter_settle(TURNS));
    owed_tap = (simfs_watch){.fail_removes = true};
    simfs_watch_set(&mediakit_fs, &owed_tap);
    mediakit_store.config.files = mediakit_files();
    porter_wait(HOUR_MS - SOON_MS);
    memcpy(porter_driver.owed[0].hash, hashes[0].hash, UPLOAD_HASH_BYTES);
    porter_driver.owed[0].failed = true;
    porter_driver.owed_count = 1;
    arm_owed_at_now();
    porter_wait(SOON_MS);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, owed_tap.lists, 2);
    owed_tap.lists = 0;
    owed_tap.fail_removes = false;
    porter_wait(MINUTE_MS);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, owed_tap.lists, 0);
    porter_wait(HOUR_MS - MINUTE_MS - 1u);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, owed_tap.lists, 0);
    porter_wait(1u);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, owed_tap.lists, 2);
}

static void plant_in_stage(uint32_t row, mbook_stage stage) {
    memset(&porter_driver.uploads.rows[row], 0, sizeof porter_driver.uploads.rows[row]);
    memset(&porter_driver.jobs[row], 0, sizeof porter_driver.jobs[row]);
    porter_driver.uploads.rows[row].stage = stage;
    porter_driver.uploads.rows[row].upload = OTHER_UPLOAD + row;
    porter_driver.uploads.rows[row].since_ms = UINT64_MAX;
    porter_driver.jobs[row].finish.stored = 1;
    porter_driver.jobs[row].stored.added = 1;
    memcpy(porter_driver.jobs[row].stored.parts[0], hashes[row].hash, UPLOAD_HASH_BYTES);
}

static void t_a_restart_clears_storing_telling_and_waiting_by_fate(ctest_t *test) {
    drv_turn restart_turn = {.starts = 0, .accept = true};
    CHECK(test, start());
    refusing = false;
    CHECK_EQ_U64(test, uploaded(), MEDIA_STATUS_OK);
    CHECK(test, porter_settle(TURNS));
    plant_in_stage(0, MBOOK_STAGE_STORING);
    plant_in_stage(1, MBOOK_STAGE_TELLING);
    plant_in_stage(2, MBOOK_STAGE_WAITING);
    porter_used = hashes[0];
    porter_erased = hashes[1];
    restart_turn.starts = evhost_starts(&porter_host) + 1u;
    porter_turn_as(&restart_turn);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, files_there(), 1u);
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
    plant_in_stage(0, MBOOK_STAGE_WAITING);
    porter_driver.jobs[0].stored.added = 0;
    porter_used = (upload_hash){0};
    restart_turn.starts++;
    porter_turn_as(&restart_turn);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, files_there(), 1u);
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
}

static void t_sixteen_failing_clearing_rows_list_once_per_turn(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, porter_settle(TURNS));
    owed_tap = (simfs_watch){.fail_lists = true, .fail_removes = true};
    simfs_watch_set(&mediakit_fs, &owed_tap);
    mediakit_store.config.files = mediakit_files();
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        memset(&porter_driver.uploads.rows[row], 0, sizeof porter_driver.uploads.rows[row]);
        memset(&porter_driver.jobs[row], 0, sizeof porter_driver.jobs[row]);
        porter_driver.uploads.rows[row].stage = MBOOK_STAGE_CLEARING;
        porter_driver.jobs[row].finish.stored = 1;
        porter_driver.jobs[row].stored.added = 1;
        porter_driver.jobs[row].wait = 2;
        memset(porter_driver.jobs[row].stored.parts[0], 0x55, UPLOAD_HASH_BYTES);
        porter_driver.jobs[row].stored.parts[0][0] = (unsigned char)row;
    }
    arm_owed_at_now();
    porter_wait(MINUTE_MS);
    porter_turn();
    CHECK_EQ_U64(test, owed_tap.lists, 1);
}

CTEST_SUITE("mserve_owed",
            {"a_file_of_a_refused_upload_that_stays_goes_after_a_minute", t_a_file_of_a_refused_upload_that_stays_goes_after_a_minute},
            {"a_waiting_file_holds_no_other_upload", t_a_waiting_file_holds_no_other_upload},
            {"an_owed_file_keeps_no_part_and_no_room", t_an_owed_file_keeps_no_part_and_no_room},
            {"a_full_list_keeps_the_place_but_no_part_and_no_room", t_a_full_list_keeps_the_place_but_no_part_and_no_room},
            {"a_file_another_upload_held_goes_when_that_one_is_refused_too",
             t_a_file_another_upload_held_goes_when_that_one_is_refused_too},
            {"a_store_that_never_opened_owes_no_file", t_a_store_that_never_opened_owes_no_file},
            {"a_listing_that_fails_is_no_file_and_is_done_again", t_a_listing_that_fails_is_no_file_and_is_done_again},
            {"an_erased_file_that_stays_goes_after_an_hour", t_an_erased_file_that_stays_goes_after_an_hour},
            {"a_sweep_that_is_asked_for_does_not_forget_what_is_owed", t_a_sweep_that_is_asked_for_does_not_forget_what_is_owed},
            {"an_evhost_restart_keeps_owed_and_clearing_files", t_an_evhost_restart_keeps_owed_and_clearing_files},
            {"an_unknown_file_is_asked_again_after_restart", t_an_unknown_file_is_asked_again_after_restart},
            {"many_failing_owed_files_list_once_per_minute", t_many_failing_owed_files_list_once_per_minute},
            {"held_files_with_a_full_list_owe_nothing", t_held_files_with_a_full_list_owe_nothing},
            {"a_clock_at_max_does_not_spin", t_a_clock_at_max_does_not_spin},
            {"an_owed_file_and_hourly_pass_do_not_move_each_other", t_an_owed_file_and_hourly_pass_do_not_move_each_other},
            {"a_restart_clears_storing_telling_and_waiting_by_fate", t_a_restart_clears_storing_telling_and_waiting_by_fate},
            {"sixteen_failing_clearing_rows_list_once_per_turn", t_sixteen_failing_clearing_rows_list_once_per_turn})
