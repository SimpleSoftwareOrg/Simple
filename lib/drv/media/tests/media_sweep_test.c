#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"
#include "lib/sim/simfs/tests/simfs_tap.h"

static const unsigned char CONTENT[] = {1, 2, 3};

static bool plant(const char *name) {
    return mediakit_put_file(core_str_from_cstr(name), CONTENT, sizeof CONTENT);
}

static bool exists(const char *name) {
    return mediakit_exists(core_str_from_cstr(name));
}

static void t_a_sweep_without_open_uploads_removes_every_staging_file(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(1, 0, 16, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(2, 0, 16, 2), MEDIA_OK);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 2, 1, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(3, 5, 4, 3), MEDIA_OK);
    CHECK(test, plant("notes"));
    CHECK(test, plant("part"));
    CHECK(test, plant("part!"));
    CHECK(test, plant("partition"));
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    CHECK(test, exists("notes") && exists("part") && exists("part!") && exists("partition"));
}

static void t_open_uploads_keep_their_staging_files(ctest_t *test) {
    const uint32_t open[] = {7, 4294967295u};
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(7, 0, 16, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(7, 63, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(4294967295u, 1, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(8, 0, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(6, 0, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, open, 2), MEDIA_OK);
    CHECK(test, mediakit_staging_exists(7, 0) && mediakit_staging_exists(7, 63) && mediakit_staging_exists(4294967295u, 1));
    CHECK(test, !mediakit_staging_exists(8, 0) && !mediakit_staging_exists(6, 0));
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, open, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_count().stagings, 2);
}

static void t_a_staging_name_the_store_never_writes_is_removed(ctest_t *test) {
    const uint32_t open[] = {10};
    const char *const names[] = {"part-", "part-0000000a", "part-0000000a-0", "part-0000000a-01x", "part-0000000A-01",
                                 "part-00000000-01", "part-0000000a-40", "part-0000000a+01", "part-0000000g-01", "part-zz"};
    CHECK(test, mediakit_start(16, 0));
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) CHECK(test, plant(names[index]));
    CHECK(test, plant("part-0000000a-3f"));
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, open, 1), MEDIA_OK);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) CHECK(test, !exists(names[index]));
    CHECK(test, exists("part-0000000a-3f"));
}

static void t_a_sweep_crosses_listing_pages(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    for (uint32_t part = 0; part < 40; part++) CHECK_EQ_U64(test, mediakit_write(5, part, 2, part), MEDIA_OK);
    for (uint32_t upload = 1; upload <= 260; upload++) CHECK_EQ_U64(test, mediakit_write(upload + 100, 0, 2, upload), MEDIA_OK);
    CHECK(test, mediakit_count().stagings > MEDIA_LISTING);
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
}

static void t_a_sweep_refuses_a_missing_open_set_and_reports_a_failing_disk(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(5, 0, 2, 1), MEDIA_OK);
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_sweep(NULL, NULL, 0), MEDIA_REFUSED);
    CHECK(test, mediakit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_DISK);
    CHECK(test, mediakit_staging_exists(5, 0));
    CHECK(test, mediakit_fault(SIMFS_FAULT_DIE, 1));
    CHECK_EQ_U64(test, mediakit_write(9, 0, 2, 1), MEDIA_DISK);
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_DISK);
    CHECK(test, simfs_revive(&mediakit_fs));
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
}

static simfs_tap sweep_tap;

static void t_a_failed_listing_still_releases_closed_promises(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    for (uint32_t upload = 1; upload <= MEDIA_OPENS_MAX; upload++) {
        CHECK_EQ_U64(test, media_admit(&mediakit_store, upload, 16), MEDIA_OK);
    }
    CHECK_EQ_U64(test, media_admit(&mediakit_store, MEDIA_OPENS_MAX + 1u, 16), MEDIA_BUSY);
    sweep_tap = (simfs_tap){.fail_lists = true};
    mediakit_store.config.files = simfs_tap_port(&sweep_tap, mediakit_files());
    mediakit_store.uncounted = true;
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_DISK);
    CHECK_EQ_U64(test, sweep_tap.lists, 1);
    sweep_tap.fail_lists = false;
    CHECK_EQ_U64(test, media_admit(&mediakit_store, MEDIA_OPENS_MAX + 1u, 16), MEDIA_OK);
}

static void t_an_uncounted_sweep_lists_once(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(1, 0, 16, 1), MEDIA_OK);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 1, 1, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(2, 0, 8, 2), MEDIA_OK);
    sweep_tap = (simfs_tap){0};
    mediakit_store.config.files = simfs_tap_port(&sweep_tap, mediakit_files());
    mediakit_store.uncounted = true;
    mediakit_store.used = (media_usage){.bytes = 0, .files = 0};
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_OK);
    CHECK_EQ_U64(test, sweep_tap.lists, 1);
    CHECK(test, !mediakit_store.uncounted && mediakit_store.used.files == 1 && mediakit_store.used.bytes == 16);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
}

CTEST_SUITE("media_sweep",
            {"a_sweep_without_open_uploads_removes_every_staging_file", t_a_sweep_without_open_uploads_removes_every_staging_file},
            {"open_uploads_keep_their_staging_files", t_open_uploads_keep_their_staging_files},
            {"a_staging_name_the_store_never_writes_is_removed", t_a_staging_name_the_store_never_writes_is_removed},
            {"a_sweep_crosses_listing_pages", t_a_sweep_crosses_listing_pages},
            {"a_sweep_refuses_a_missing_open_set_and_reports_a_failing_disk",
             t_a_sweep_refuses_a_missing_open_set_and_reports_a_failing_disk},
            {"a_failed_listing_still_releases_closed_promises", t_a_failed_listing_still_releases_closed_promises},
            {"an_uncounted_sweep_lists_once", t_an_uncounted_sweep_lists_once})
