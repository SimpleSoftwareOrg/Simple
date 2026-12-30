#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { PARTS = 3, LAST_BYTES = 100, BIG = 2 * UPLOAD_PART_BYTES + LAST_BYTES, TURNS = 12 };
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

static uint32_t uploaded(void) {
    uint32_t upload = porter_loaded(BIG, 1);
    for (uint32_t part = 0; part < PARTS; part++) {
        size_t len = part + 1u < PARTS ? UPLOAD_PART_BYTES : LAST_BYTES;
        mediakit_digest(porter_content + (size_t)part * UPLOAD_PART_BYTES, len, hashes[part].hash);
    }
    return porter_status(porter_settle_one(porter_done(upload)));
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

CTEST_SUITE("mserve_owed",
            {"a_file_of_a_refused_upload_that_stays_goes_after_a_minute", t_a_file_of_a_refused_upload_that_stays_goes_after_a_minute},
            {"a_waiting_file_holds_no_other_upload", t_a_waiting_file_holds_no_other_upload},
            {"an_erased_file_that_stays_goes_after_an_hour", t_an_erased_file_that_stays_goes_after_an_hour},
            {"a_sweep_that_is_asked_for_does_not_forget_what_is_owed", t_a_sweep_that_is_asked_for_does_not_forget_what_is_owed})
