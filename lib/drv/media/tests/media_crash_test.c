#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

enum { PART = MEDIAKIT_SMALL_PART, LAST = 7, UPLOAD = 12, OTHER = 13, PART_STEPS = 4, DONE_STEPS = 12, FINAL_STEPS = 8, SWEEP_STEPS = 6 };

static unsigned char first[PART];
static unsigned char second[LAST];
static unsigned char older[PART];

static bool prepare(void) {
    if (!mediakit_start(PART, 0)) return false;
    mediakit_fill(first, PART, 1);
    mediakit_fill(second, LAST, 2);
    mediakit_fill(older, PART, 3);
    if (mediakit_write(UPLOAD, 0, PART, 1) != MEDIA_OK || mediakit_write(UPLOAD, 1, LAST, 2) != MEDIA_OK) return false;
    return mediakit_write(OTHER, 0, PART, 3) == MEDIA_OK;
}

static bool restarted(void) {
    media_store_config config = mediakit_store.config;
    return simfs_revive(&mediakit_fs) && media_store_init(&mediakit_store, &config);
}

static bool staging_whole_or_gone(uint32_t upload, uint32_t part, const unsigned char *bytes, size_t len) {
    return !mediakit_staging_exists(upload, part) || mediakit_holds(mediakit_staging_name(upload, part), bytes, len);
}

static uint64_t steps_of_done(void) {
    uint64_t before = simfs_steps(&mediakit_fs);
    if (media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored) != MEDIA_OK) return 0;
    return simfs_steps(&mediakit_fs) - before;
}

static void crash_done_at(ctest_t *test, uint64_t point) {
    media_outcome again;
    CHECK(test, prepare());
    CHECK(test, mediakit_fault(SIMFS_FAULT_DIE, point));
    CHECK(test, (media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored) == MEDIA_OK) == (point > FINAL_STEPS));
    CHECK(test, restarted());
    CHECK_EQ_U64(test, mediakit_count().unsound, 0);
    CHECK(test, staging_whole_or_gone(UPLOAD, 0, first, PART));
    CHECK(test, staging_whole_or_gone(UPLOAD, 1, second, LAST));
    again = media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored);
    CHECK(test, again == MEDIA_OK || (again == MEDIA_INCOMPLETE && point > FINAL_STEPS + 1u));
    CHECK_EQ_U64(test, mediakit_count().unsound, 0);
    CHECK_EQ_U64(test, mediakit_count().finals, 2);
}

static void t_done_takes_twelve_steps(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_U64(test, steps_of_done(), DONE_STEPS);
}

static void t_a_crash_at_every_step_of_done_leaves_sound_files(ctest_t *test) {
    for (uint64_t point = 1; point <= DONE_STEPS + 1u; point++) crash_done_at(test, point);
}

static void crash_rewrite_at(ctest_t *test, uint64_t point) {
    media_outcome outcome;
    CHECK(test, prepare());
    CHECK(test, mediakit_fault(SIMFS_FAULT_DIE, point));
    mediakit_fill(mediakit_body, PART, 3);
    outcome = media_part_write(&mediakit_store, (media_part_id){.upload = UPLOAD, .part = 0}, mediakit_body, PART);
    CHECK_EQ_U64(test, outcome == MEDIA_OK, point > PART_STEPS);
    CHECK(test, restarted());
    CHECK(test, mediakit_holds(mediakit_staging_name(UPLOAD, 0), point >= PART_STEPS ? older : first, PART));
}

static void crash_new_part_at(ctest_t *test, uint64_t point) {
    media_outcome outcome;
    CHECK(test, prepare());
    CHECK(test, mediakit_fault(SIMFS_FAULT_DIE, point));
    outcome = media_part_write(&mediakit_store, (media_part_id){.upload = 50, .part = 1}, older, PART);
    CHECK_EQ_U64(test, outcome == MEDIA_OK, point > PART_STEPS);
    CHECK(test, restarted());
    CHECK(test, staging_whole_or_gone(50, 1, older, PART));
    CHECK_EQ_U64(test, mediakit_staging_exists(50, 1), point >= PART_STEPS);
}

static void t_a_crash_at_every_step_of_a_part_write_leaves_it_whole_or_old(ctest_t *test) {
    for (uint64_t point = 1; point <= PART_STEPS + 1u; point++) {
        crash_rewrite_at(test, point);
        crash_new_part_at(test, point);
    }
}

static void t_a_crash_at_every_step_of_a_sweep_leaves_whole_files(ctest_t *test) {
    for (uint64_t point = 1; point <= SWEEP_STEPS + 1u; point++) {
        CHECK(test, prepare());
        CHECK(test, mediakit_fault(SIMFS_FAULT_DIE, point));
        CHECK(test, (media_sweep(&mediakit_store, NULL, 0) == MEDIA_OK) == (point > SWEEP_STEPS));
        CHECK(test, restarted());
        CHECK(test, staging_whole_or_gone(UPLOAD, 0, first, PART));
        CHECK(test, staging_whole_or_gone(UPLOAD, 1, second, LAST));
        CHECK(test, staging_whole_or_gone(OTHER, 0, older, PART));
        CHECK_EQ_U64(test, mediakit_count().stagings, point > SWEEP_STEPS ? 0 : 3 - point / 2u);
        CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_OK);
        CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    }
}

CTEST_SUITE("media_crash",
            {"done_takes_twelve_steps", t_done_takes_twelve_steps},
            {"a_crash_at_every_step_of_done_leaves_sound_files", t_a_crash_at_every_step_of_done_leaves_sound_files},
            {"a_crash_at_every_step_of_a_part_write_leaves_it_whole_or_old",
             t_a_crash_at_every_step_of_a_part_write_leaves_it_whole_or_old},
            {"a_crash_at_every_step_of_a_sweep_leaves_whole_files", t_a_crash_at_every_step_of_a_sweep_leaves_whole_files})
