#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { SMALL = 3000, TURNS = 12 };

static upload_hash kept(void) {
    upload_hash hash;
    uint32_t upload = porter_loaded(SMALL, 1);
    (void)porter_settle_one(porter_done(upload));
    mediakit_digest(porter_content, SMALL, hash.hash);
    return hash;
}

static bool there(const upload_hash *hash) {
    return mediakit_exists(mediakit_hash_name(hash->hash));
}

static bool swept(uint64_t starts) {
    return porter_sweep_push(starts) && porter_settle(TURNS);
}

static void t_a_sweep_removes_only_erased_files(ctest_t *test) {
    uint32_t finals;
    upload_hash hash;
    CHECK(test, porter_start());
    hash = kept();
    finals = mediakit_count().finals;
    CHECK(test, swept(evhost_starts(&porter_host)));
    CHECK_EQ_U64(test, mediakit_count().finals, finals);
    porter_erased = hash;
    CHECK(test, swept(evhost_starts(&porter_host) + 1u));
    CHECK(test, there(&hash));
    CHECK(test, swept(evhost_starts(&porter_host)));
    CHECK(test, !there(&hash));
    CHECK_EQ_U64(test, mediakit_count().finals, finals - 1);
}

static void t_every_start_sweeps_once_without_being_asked(ctest_t *test) {
    upload_hash hash;
    CHECK(test, porter_start());
    hash = kept();
    porter_erased = hash;
    porter_uploads = false;
    CHECK(test, porter_restart());
    CHECK(test, there(&hash));
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !there(&hash));
}

static bool stored_by_now(void) {
    mbook_stage stage = porter_driver.uploads.rows[0].stage;
    return stage == MBOOK_STAGE_TELLING || stage == MBOOK_STAGE_FREE;
}

static bool uploading_again(void) {
    uint32_t upload = porter_loaded(SMALL, 1);
    return upload != 0 && porter_done(upload) != NULL && porter_settle(1);
}

static void t_a_sweep_leaves_content_that_is_being_uploaded_again(ctest_t *test) {
    upload_hash hash;
    CHECK(test, porter_start());
    hash = kept();
    CHECK(test, uploading_again());
    porter_erased = hash;
    CHECK(test, porter_sweep_push(evhost_starts(&porter_host)));
    for (uint32_t turn = 0; turn < TURNS && !stored_by_now(); turn++) (void)porter_settle(1);
    CHECK(test, stored_by_now());
    CHECK(test, there(&hash));
    memset(&porter_erased, 0, sizeof porter_erased);
    porter_used = hash;
    CHECK(test, porter_settle(TURNS) && there(&hash));
    CHECK_EQ_U64(test, porter_book.recorded, 2);
}

static void t_without_the_answer_about_files_nothing_is_removed(ctest_t *test) {
    mserve_config config;
    upload_hash hash;
    CHECK(test, porter_start());
    hash = kept();
    porter_erased = hash;
    config = porter_config();
    config.fate.look = NULL;
    CHECK(test, !mserve_init(&porter_driver, &config));
    config.uploads = false;
    CHECK(test, mserve_init(&porter_driver, &config));
    CHECK(test, porter_settle(TURNS));
    CHECK(test, swept(evhost_starts(&porter_host)));
    CHECK(test, there(&hash));
}

CTEST_SUITE("mserve_sweep", {"a_sweep_removes_only_erased_files", t_a_sweep_removes_only_erased_files},
            {"every_start_sweeps_once_without_being_asked", t_every_start_sweeps_once_without_being_asked},
            {"a_sweep_leaves_content_that_is_being_uploaded_again", t_a_sweep_leaves_content_that_is_being_uploaded_again},
            {"without_the_answer_about_files_nothing_is_removed", t_without_the_answer_about_files_nothing_is_removed})
