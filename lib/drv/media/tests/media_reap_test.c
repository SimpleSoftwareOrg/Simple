#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"
#include "lib/sim/simfs/tests/simfs_tap.h"

enum { MANY = 300, TURNS = 100 };

typedef struct unwanted_set {
    uint32_t asked;
    bool all;
    unsigned char hash[MEDIA_HASH_BYTES];
} unwanted_set;

static unwanted_set wanted_gone;
static uint32_t asked_about;
static bool first_unreadable;
static media_reap reap;

static bool is_unwanted(const void *context, const unsigned char *hash) {
    const unwanted_set *set = context;
    asked_about++;
    return set->all || memcmp(set->hash, hash, MEDIA_HASH_BYTES) == 0;
}

static const media_index *unwanted(void) {
    static const media_index index = {.context = &wanted_gone, .known = is_unwanted};
    return &index;
}

static bool keep(uint32_t upload, uint32_t seed) {
    if (mediakit_write(upload, 0, 8, seed) != MEDIA_OK) return false;
    return media_done(&mediakit_store, upload, 1, &mediakit_stored) == MEDIA_OK;
}

static uint32_t run_out(void) {
    uint32_t turns = 0;
    while (reap.running && turns < TURNS) {
        turns++;
        if (media_reap_step(&mediakit_store, &reap, unwanted()) != MEDIA_OK) return TURNS;
    }
    return turns;
}

static bool fresh(void) {
    memset(&wanted_gone, 0, sizeof wanted_gone);
    asked_about = 0;
    return mediakit_start(16, 0);
}

static void t_only_the_files_nobody_wants_are_removed(ctest_t *test) {
    CHECK(test, fresh());
    CHECK(test, keep(1, 1) && keep(2, 2) && keep(3, 3));
    memcpy(wanted_gone.hash, mediakit_stored.parts[0], MEDIA_HASH_BYTES);
    CHECK_EQ_U64(test, mediakit_write(4, 0, 8, 4), MEDIA_OK);
    CHECK(test, mediakit_put_file(core_str_from_cstr("notes"), mediakit_body, 3));
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, run_out(), 2);
    CHECK_EQ_U64(test, asked_about, 3);
    CHECK_EQ_U64(test, mediakit_count().finals, 2);
    CHECK(test, !mediakit_exists(mediakit_hash_name(wanted_gone.hash)));
    CHECK(test, mediakit_staging_exists(4, 0) && mediakit_exists(core_str_from_cstr("notes")));
    CHECK_EQ_U64(test, mediakit_store.used.files, 2);
}

static bool disk_dead(void) {
    if (!mediakit_fault(SIMFS_FAULT_DIE, 1)) return false;
    return simfs_append_sync(&mediakit_fs, core_str_from_cstr("last"), "x", 1) != PORTS_KFS_OK;
}

static ports_kfs_err_t live_and_remove(void *context, core_str_t name) {
    (void)context;
    return simfs_revive(&mediakit_fs) ? simfs_remove(&mediakit_fs, name) : PORTS_KFS_E_IO;
}

static bool is_unwanted_and_the_first_unreadable(const void *context, const unsigned char *hash) {
    bool unwanted_too = is_unwanted(context, hash);
    if (asked_about == 1) first_unreadable = disk_dead();
    return unwanted_too;
}

static void t_a_file_that_cannot_be_read_goes_and_so_does_the_one_behind_it(ctest_t *test) {
    static const media_index index = {.context = &wanted_gone, .known = is_unwanted_and_the_first_unreadable};
    static ports_kfs_ops_t operations;
    CHECK(test, fresh());
    CHECK(test, keep(1, 1) && keep(2, 2));
    wanted_gone.all = true;
    first_unreadable = false;
    operations = *mediakit_files().ops;
    operations.remove = live_and_remove;
    mediakit_store.config.files.ops = &operations;
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, &index), MEDIA_OK);
    CHECK(test, first_unreadable && asked_about == 2);
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
    CHECK(test, mediakit_store.used.files == 0 && mediakit_store.used.bytes == 0);
}

static void t_a_turn_removes_at_most_eight_files(ctest_t *test) {
    CHECK(test, fresh());
    for (uint32_t upload = 1; upload <= 20; upload++) CHECK(test, keep(upload, upload));
    wanted_gone.all = true;
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, unwanted()), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_count().finals, 20 - MEDIA_REAP_DROPS);
    CHECK(test, reap.running);
    CHECK(test, run_out() < TURNS);
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
    CHECK_EQ_U64(test, mediakit_store.used.bytes, 0);
}

static void t_a_pass_crosses_listing_pages(ctest_t *test) {
    CHECK(test, fresh());
    for (uint32_t upload = 1; upload <= MANY; upload++) CHECK(test, keep(upload, upload));
    memcpy(wanted_gone.hash, mediakit_stored.parts[0], MEDIA_HASH_BYTES);
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, run_out(), 3);
    CHECK_EQ_U64(test, asked_about, MANY);
    CHECK_EQ_U64(test, mediakit_count().finals, MANY - 1);
}

static void t_a_pass_that_cannot_go_on_ends(ctest_t *test) {
    const media_index nobody = {.context = NULL, .known = NULL};
    CHECK(test, fresh());
    CHECK(test, keep(1, 1));
    wanted_gone.all = true;
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, unwanted()), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, &nobody), MEDIA_REFUSED);
    CHECK(test, !reap.running);
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, media_reap_step(NULL, &reap, unwanted()), MEDIA_REFUSED);
    media_reap_begin(&reap);
    CHECK(test, disk_dead());
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, unwanted()), MEDIA_DISK);
    CHECK(test, !reap.running && reap.missed == 0);
}

static void t_a_file_that_stays_is_counted_and_the_pass_goes_on(ctest_t *test) {
    CHECK(test, fresh());
    CHECK(test, keep(1, 1) && keep(2, 2) && keep(3, 3));
    wanted_gone.all = true;
    media_reap_begin(&reap);
    CHECK(test, mediakit_fault(SIMFS_FAULT_FSYNC_IO, 2));
    CHECK(test, run_out() < TURNS);
    CHECK_EQ_U64(test, reap.missed, 1);
    CHECK_EQ_U64(test, asked_about, 3);
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, reap.missed, 0);
    CHECK(test, run_out() < TURNS);
    CHECK(test, reap.missed == 0 && mediakit_count().finals == 0);
}

static void t_a_finish_tells_which_files_it_added(ctest_t *test) {
    CHECK(test, fresh());
    CHECK(test, keep(1, 1));
    CHECK_EQ_U64(test, mediakit_stored.added, 1);
    CHECK_EQ_U64(test, mediakit_write(2, 0, 16, 5), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(2, 1, 8, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(2, 2, 8, 6), MEDIA_OK);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 2, 2, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_stored.added, 1);
}

static ports_kfs_err_t live_remove_and_die(void *context, core_str_t name) {
    ports_kfs_err_t removed = live_and_remove(context, name);
    return disk_dead() ? removed : PORTS_KFS_E_IO;
}

static void t_reap_step_reports_unreadable_size_recount_failure(ctest_t *test) {
    static const media_index index = {.context = &wanted_gone, .known = is_unwanted_and_the_first_unreadable};
    static ports_kfs_ops_t operations;
    CHECK(test, fresh());
    CHECK(test, keep(1, 1));
    wanted_gone.all = true;
    first_unreadable = false;
    operations = *mediakit_files().ops;
    operations.remove = live_remove_and_die;
    mediakit_store.config.files.ops = &operations;
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, &index), MEDIA_DISK);
    CHECK(test, first_unreadable && !reap.running && mediakit_store.uncounted);
}

static simfs_tap reap_tap;

static void t_a_listing_saying_more_with_no_entries_fails(ctest_t *test) {
    CHECK(test, fresh());
    reap_tap = (simfs_tap){.empty_more = true};
    mediakit_store.config.files = simfs_tap_port(&reap_tap, mediakit_files());
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, unwanted()), MEDIA_DISK);
    CHECK(test, !reap.running && mediakit_store.uncounted);
}

static void t_an_empty_first_page_clears_uncounted(ctest_t *test) {
    CHECK(test, fresh());
    reap_tap = (simfs_tap){0};
    mediakit_store.config.files = simfs_tap_port(&reap_tap, mediakit_files());
    mediakit_store.uncounted = true;
    mediakit_store.used = (media_usage){.bytes = 99, .files = 3};
    media_reap_begin(&reap);
    CHECK_EQ_U64(test, media_reap_step(&mediakit_store, &reap, unwanted()), MEDIA_OK);
    CHECK(test, !reap.running && !mediakit_store.uncounted);
    CHECK(test, mediakit_store.used.bytes == 0 && mediakit_store.used.files == 0);
    CHECK_EQ_U64(test, reap_tap.lists, 1);
}

CTEST_SUITE("media_reap", {"only_the_files_nobody_wants_are_removed", t_only_the_files_nobody_wants_are_removed},
            {"a_file_that_cannot_be_read_goes_and_so_does_the_one_behind_it", t_a_file_that_cannot_be_read_goes_and_so_does_the_one_behind_it},
            {"a_turn_removes_at_most_eight_files", t_a_turn_removes_at_most_eight_files},
            {"a_pass_crosses_listing_pages", t_a_pass_crosses_listing_pages},
            {"a_pass_that_cannot_go_on_ends", t_a_pass_that_cannot_go_on_ends},
            {"a_file_that_stays_is_counted_and_the_pass_goes_on", t_a_file_that_stays_is_counted_and_the_pass_goes_on},
            {"a_finish_tells_which_files_it_added", t_a_finish_tells_which_files_it_added},
            {"reap_step_reports_unreadable_size_recount_failure", t_reap_step_reports_unreadable_size_recount_failure},
            {"a_listing_saying_more_with_no_entries_fails", t_a_listing_saying_more_with_no_entries_fails},
            {"an_empty_first_page_clears_uncounted", t_an_empty_first_page_clears_uncounted})
