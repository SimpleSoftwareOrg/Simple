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
    CHECK(test, port.idle_ms(port.self) > 0);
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
    porter_driver.owed_again_ms = UINT64_MAX;
    CHECK(test, mediakit_fault(SIMFS_FAULT_RENAME_IO, PARTS));
    CHECK(test, porter_status(porter_settle_one(porter_done(upload))) != MEDIA_STATUS_OK);
    CHECK(test, owes_the_second(0));
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].stage, MBOOK_STAGE_CLEARING);
    CHECK_EQ_U64(test, promised() + mediakit_count().stagings, 0);
    CHECK(test, port.rests(port.self));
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
            {"a_sweep_that_is_asked_for_does_not_forget_what_is_owed", t_a_sweep_that_is_asked_for_does_not_forget_what_is_owed})
