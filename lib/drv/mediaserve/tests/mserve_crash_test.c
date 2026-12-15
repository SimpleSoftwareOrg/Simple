#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { BYTES = UPLOAD_PART_BYTES + 100, PARTS = 2, TURNS = 12, POINTS = 80 };

typedef struct ending {
    bool told;
    bool recorded;
} ending;

static bool start_again(void) {
    media_store_config config = mediakit_store.config;
    return simfs_revive(&mediakit_fs) && media_store_init(&mediakit_store, &config) && porter_restart();
}

static uint32_t parts_there(void) {
    uint32_t count = 0;
    for (uint32_t part = 0; part < PARTS; part++) {
        const unsigned char *bytes = porter_content + (size_t)part * UPLOAD_PART_BYTES;
        size_t len = part + 1u < PARTS ? UPLOAD_PART_BYTES : BYTES - UPLOAD_PART_BYTES;
        unsigned char hash[MEDIA_HASH_BYTES];
        mediakit_digest(bytes, len, hash);
        count += mediakit_final_holds(hash, bytes, len) ? 1u : 0u;
    }
    return count;
}

static ending finish_and_start_again(ctest_t *test, const porter_client *client) {
    ending seen = {.told = false, .recorded = false};
    CHECK(test, client != NULL);
    if (client == NULL) return seen;
    (void)porter_settle(TURNS);
    seen.told = porter_status(client) == MEDIA_STATUS_OK;
    CHECK(test, start_again());
    CHECK(test, porter_settle(TURNS));
    seen.recorded = porter_book.recorded == 1;
    CHECK(test, seen.recorded || !seen.told);
    CHECK(test, !seen.recorded || parts_there() == PARTS);
    CHECK_EQ_U64(test, mediakit_count().unsound, 0);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    return seen;
}

static void t_a_dying_media_disk_never_leaves_a_record_without_its_files(ctest_t *test) {
    uint32_t failed = 0;
    ending seen = {.told = false, .recorded = false};
    for (uint64_t point = 1; point <= POINTS && !seen.told; point++) {
        uint32_t upload;
        CHECK(test, porter_start());
        upload = porter_loaded(BYTES, 1);
        CHECK(test, upload != 0 && mediakit_fault(SIMFS_FAULT_DIE, point));
        seen = finish_and_start_again(test, porter_done(upload));
        failed += seen.recorded ? 0u : 1u;
    }
    CHECK(test, seen.told);
    CHECK_EQ_U64(test, failed, 2 * 4);
}

static ending dying_log_at(ctest_t *test, uint64_t point) {
    uint32_t upload;
    CHECK(test, porter_start());
    upload = porter_loaded(BYTES, 1);
    CHECK(test, upload != 0 && porter_log_dies(point));
    return finish_and_start_again(test, porter_done(upload));
}

static void t_a_dying_log_never_confirms_what_it_did_not_keep(ctest_t *test) {
    uint32_t failed = 0;
    uint32_t silent = 0;
    ending seen = {.told = false, .recorded = false};
    for (uint64_t point = 1; point <= POINTS && !seen.told; point++) {
        seen = dying_log_at(test, point);
        failed += seen.recorded ? 0u : 1u;
        silent += seen.recorded && !seen.told ? 1u : 0u;
    }
    CHECK(test, seen.told);
    CHECK(test, failed > 0);
    CHECK(test, silent <= 1);
}

static void t_a_part_confirmed_before_a_crash_is_reported_missing_afterwards(ctest_t *test) {
    uint32_t upload;
    CHECK(test, porter_start());
    upload = porter_loaded(BYTES, 1);
    CHECK(test, upload != 0);
    CHECK(test, start_again() && porter_settle(TURNS));
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(upload))), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_status(porter_part(upload, 0, UPLOAD_PART_BYTES)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_book.recorded, 0);
}

CTEST_SUITE("mserve_crash",
            {"a_dying_media_disk_never_leaves_a_record_without_its_files", t_a_dying_media_disk_never_leaves_a_record_without_its_files},
            {"a_dying_log_never_confirms_what_it_did_not_keep", t_a_dying_log_never_confirms_what_it_did_not_keep},
            {"a_part_confirmed_before_a_crash_is_reported_missing_afterwards",
             t_a_part_confirmed_before_a_crash_is_reported_missing_afterwards})
