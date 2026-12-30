#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"
#include "lib/sim/simfs/tests/simfs_tap.h"

enum { PART = MEDIAKIT_SMALL_PART, CAP = 40, MANY = 300 };

static bool start_capped(uint64_t cap_bytes, uint64_t reserve_bytes) {
    media_store_config config;
    if (!mediakit_start(PART, 0)) return false;
    config = mediakit_store.config;
    config.cap_bytes = cap_bytes;
    config.reserve_bytes = reserve_bytes;
    return media_store_init(&mediakit_store, &config);
}

static bool started_again(void) {
    media_store_config config = mediakit_store.config;
    return media_store_init(&mediakit_store, &config);
}

static media_outcome part(uint32_t upload, uint32_t number, size_t len, uint32_t seed) {
    mediakit_fill(mediakit_body, len, seed);
    return media_part_write(&mediakit_store, (media_part_id){.upload = upload, .part = number}, mediakit_body, len);
}

static media_outcome stored_whole(uint32_t upload, size_t len, uint32_t seed) {
    media_outcome outcome = media_admit(&mediakit_store, upload, len);
    if (outcome == MEDIA_OK) outcome = part(upload, 0, len, seed);
    return outcome == MEDIA_OK ? media_done(&mediakit_store, upload, 1, &mediakit_stored) : outcome;
}

static bool uses(uint64_t bytes, uint64_t files) {
    return mediakit_store.used.bytes == bytes && mediakit_store.used.files == files;
}

static void t_the_cap_counts_files_and_open_uploads(ctest_t *test) {
    CHECK(test, !start_capped(0, 0));
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, CAP + 1), MEDIA_FULL);
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    CHECK(test, uses(PART, 1));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 2, PART), MEDIA_OK);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 3, CAP - 2 * PART + 1), MEDIA_FULL);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 3, CAP - 2 * PART), MEDIA_OK);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 4, 1), MEDIA_FULL);
    media_release(&mediakit_store, 2);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 4, PART), MEDIA_OK);
}

static void t_a_full_store_keeps_no_byte_of_a_refused_upload(ctest_t *test) {
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, CAP + 1), MEDIA_FULL);
    CHECK_EQ_U64(test, part(1, 0, PART, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
}

static void t_a_part_past_the_admitted_bytes_is_refused(ctest_t *test) {
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, PART + 3), MEDIA_OK);
    CHECK_EQ_U64(test, part(1, 0, PART, 1), MEDIA_OK);
    CHECK_EQ_U64(test, part(1, 1, 4, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, part(1, 2, 1, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, part(1, 1, 3, 1), MEDIA_OK);
    CHECK_EQ_U64(test, part(2, 0, 1, 1), MEDIA_REFUSED);
}

static void t_the_floor_leaves_room_for_both_copies(ctest_t *test) {
    uint64_t free_bytes = 0;
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, simfs_free_bytes(&mediakit_fs, &free_bytes), PORTS_KFS_OK);
    CHECK(test, start_capped(MEDIAKIT_CAP_BYTES, free_bytes - 2 * PART));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, PART + 1), MEDIA_NO_ROOM);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, PART), MEDIA_OK);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 2, 1), MEDIA_NO_ROOM);
}

static void t_sixteen_uploads_may_be_open(ctest_t *test) {
    CHECK(test, start_capped(CAP, 0));
    for (uint32_t upload = 1; upload <= MEDIA_OPENS_MAX; upload++) {
        CHECK_EQ_U64(test, media_admit(&mediakit_store, upload, 1), MEDIA_OK);
    }
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 5, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, MEDIA_OPENS_MAX + 1, 1), MEDIA_BUSY);
    media_release(&mediakit_store, 5);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, MEDIA_OPENS_MAX + 1, 1), MEDIA_OK);
}

static void t_an_admission_needs_an_upload_and_1_to_64_mib(ctest_t *test) {
    CHECK(test, start_capped(MEDIAKIT_CAP_BYTES, 0));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 0, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, 0), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, MEDIA_TOTAL_BYTES_MAX + 1ull), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_admit(NULL, 1, 1), MEDIA_REFUSED);
    media_release(NULL, 1);
    media_release(&mediakit_store, 0);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 1, 1), MEDIA_OK);
}

static void t_the_same_content_counts_once_and_a_start_counts_again(ctest_t *test) {
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    CHECK_EQ_U64(test, stored_whole(2, PART, 1), MEDIA_OK);
    CHECK_EQ_U64(test, stored_whole(3, 5, 2), MEDIA_OK);
    CHECK(test, uses(PART + 5, 2));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, part(4, 0, 1, 4), MEDIA_OK);
    CHECK(test, started_again());
    CHECK(test, uses(PART + 5, 2));
    CHECK_EQ_U64(test, part(4, 0, 1, 4), MEDIA_REFUSED);
}

static void t_a_dropped_file_gives_its_room_back(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    CHECK(test, start_capped(PART, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    memcpy(hash, mediakit_stored.parts[0], sizeof hash);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 2, 1), MEDIA_FULL);
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, uses(0, 0) && mediakit_count().finals == 0);
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, uses(0, 0));
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 2, PART), MEDIA_OK);
    CHECK_EQ_U64(test, media_drop(&mediakit_store, NULL), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_drop(NULL, hash), MEDIA_REFUSED);
}

static void t_a_drop_that_fails_keeps_the_count(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    memcpy(hash, mediakit_stored.parts[0], sizeof hash);
    CHECK(test, mediakit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_DISK);
    CHECK(test, uses(PART, 1));
    CHECK(test, started_again());
    CHECK_EQ_U64(test, mediakit_store.used.files, mediakit_count().finals);
}

static ports_kfs_err_t live_and_remove(void *context, core_str_t name) {
    (void)context;
    return simfs_revive(&mediakit_fs) ? simfs_remove(&mediakit_fs, name) : PORTS_KFS_E_IO;
}

static bool disk_dies(void) {
    return mediakit_fault(SIMFS_FAULT_DIE, 1) && simfs_append_sync(&mediakit_fs, core_str_from_cstr("last"), "x", 1) != PORTS_KFS_OK;
}

static bool disk_fails_until_a_file_goes(ports_kfs_ops_t *operations) {
    *operations = *mediakit_files().ops;
    operations->remove = live_and_remove;
    mediakit_store.config.files.ops = operations;
    return disk_dies();
}

static void t_a_file_whose_size_cannot_be_read_goes_and_all_is_counted_again(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    static ports_kfs_ops_t operations;
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART - 1, 1), MEDIA_OK);
    memcpy(hash, mediakit_stored.parts[0], sizeof hash);
    CHECK_EQ_U64(test, stored_whole(2, PART, 2), MEDIA_OK);
    CHECK(test, disk_fails_until_a_file_goes(&operations));
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, !mediakit_exists(mediakit_hash_name(hash)));
    CHECK(test, uses(PART, 1) && mediakit_count().finals == 1);
}

static ports_kfs_err_t live_remove_and_die(void *context, core_str_t name) {
    ports_kfs_err_t removed = live_and_remove(context, name);
    return disk_dies() ? removed : PORTS_KFS_E_IO;
}

static void t_a_count_that_cannot_be_taken_again_is_taken_with_the_next_drop(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    static ports_kfs_ops_t operations;
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    memcpy(hash, mediakit_stored.parts[0], sizeof hash);
    CHECK(test, disk_fails_until_a_file_goes(&operations));
    operations.remove = live_remove_and_die;
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, simfs_revive(&mediakit_fs));
    CHECK(test, !mediakit_exists(mediakit_hash_name(hash)));
    CHECK(test, uses(PART, 1));
    operations.remove = live_and_remove;
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, uses(0, 0));
}

static ports_kfs_err_t remove_and_say_no(void *context, core_str_t name) {
    (void)context;
    return simfs_remove(&mediakit_fs, name) == PORTS_KFS_OK ? PORTS_KFS_E_IO : PORTS_KFS_E_NOT_FOUND;
}

static void t_a_file_that_went_although_the_disk_said_no_is_not_counted(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    static ports_kfs_ops_t operations;
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    memcpy(hash, mediakit_stored.parts[0], sizeof hash);
    operations = *mediakit_files().ops;
    operations.remove = remove_and_say_no;
    mediakit_store.config.files.ops = &operations;
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_DISK);
    CHECK(test, uses(0, 0));
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, uses(0, 0));
}

static void t_a_clear_removes_every_file_of_the_store_and_no_other(ctest_t *test) {
    core_str_t other = core_str_from_cstr("notes");
    CHECK(test, start_capped(MEDIAKIT_CAP_BYTES, 0));
    CHECK(test, mediakit_put_file(other, mediakit_body, 3));
    for (uint32_t upload = 1; upload <= MANY; upload++) CHECK_EQ_U64(test, stored_whole(upload, 4, upload), MEDIA_OK);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, MANY + 1, PART), MEDIA_OK);
    CHECK_EQ_U64(test, part(MANY + 1, 0, PART, 1), MEDIA_OK);
    CHECK_EQ_U64(test, media_clear(&mediakit_store), MEDIA_OK);
    CHECK(test, uses(0, 0));
    CHECK_EQ_U64(test, mediakit_count().finals + mediakit_count().stagings, 0);
    CHECK(test, mediakit_exists(other));
    CHECK_EQ_U64(test, part(MANY + 1, 0, PART, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_clear(NULL), MEDIA_REFUSED);
}

static bool is_the_one(const void *context, const unsigned char *hash) {
    return memcmp(context, hash, MEDIA_HASH_BYTES) == 0;
}

static void t_orphans_are_counted_and_kept(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    media_index index = {.context = hash, .known = is_the_one};
    media_usage orphans = {.bytes = 9, .files = 9};
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    memcpy(hash, mediakit_stored.parts[0], sizeof hash);
    CHECK_EQ_U64(test, media_orphans(&mediakit_store, &index, &orphans), MEDIA_OK);
    CHECK(test, orphans.bytes == 0 && orphans.files == 0);
    CHECK_EQ_U64(test, stored_whole(2, 5, 2), MEDIA_OK);
    CHECK_EQ_U64(test, media_orphans(&mediakit_store, &index, &orphans), MEDIA_OK);
    CHECK(test, orphans.bytes == 5 && orphans.files == 1 && mediakit_count().finals == 2);
    index.known = NULL;
    CHECK_EQ_U64(test, media_orphans(&mediakit_store, &index, &orphans), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_orphans(&mediakit_store, NULL, &orphans), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_orphans(&mediakit_store, &index, NULL), MEDIA_REFUSED);
}

static simfs_tap space_tap;

static void install_hooks(bool after, bool final_only, uint32_t target) {
    space_tap = (simfs_tap){.fail_kind = SIMFS_TAP_ANY, .fail_at = target, .name_len = final_only ? 64u : 0u, .after = after};
    mediakit_store.config.files = simfs_tap_port(&space_tap, mediakit_files());
}

static bool count_matches_or_unsure(void) {
    mediakit_census census = mediakit_count();
    if (mediakit_store.uncounted) return true;
    return census.finals == mediakit_store.used.files && census.final_bytes == mediakit_store.used.bytes;
}

static void t_a_failed_dir_fsync_on_keep_recounts_before_admit(ctest_t *test) {
    CHECK(test, start_capped(2 * PART, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    install_hooks(true, true, 2);
    CHECK_EQ_U64(test, stored_whole(2, PART, 2), MEDIA_DISK);
    space_tap.fail_at = 0;
    CHECK(test, mediakit_store.uncounted);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 3, PART), MEDIA_FULL);
    CHECK(test, uses(2 * PART, 2) && !mediakit_store.uncounted);
}

static void t_dropping_a_file_kept_past_dir_fsync_keeps_live_count(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    CHECK(test, start_capped(2 * PART, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    install_hooks(true, true, 2);
    CHECK_EQ_U64(test, stored_whole(2, PART, 2), MEDIA_DISK);
    mediakit_fill(mediakit_body, PART, 2);
    mediakit_digest(mediakit_body, PART, hash);
    space_tap.fail_at = 0;
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, uses(PART, 1) && !mediakit_store.uncounted);
}

static void t_replacing_a_larger_damaged_file_never_wraps_count(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    unsigned char larger[2 * PART];
    CHECK(test, start_capped(4 * PART, 0));
    mediakit_fill(mediakit_body, PART, 1);
    mediakit_digest(mediakit_body, PART, hash);
    mediakit_fill(larger, sizeof larger, 9);
    CHECK(test, mediakit_put_file(mediakit_hash_name(hash), larger, sizeof larger));
    mediakit_store.uncounted = true;
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    CHECK(test, uses(PART, 1) && !mediakit_store.uncounted);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 2, PART), MEDIA_OK);
}

static void t_admit_keep_done_and_sweep_recount_after_failed_recount(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    static ports_kfs_ops_t operations;
    CHECK(test, start_capped(PART, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    memcpy(hash, mediakit_stored.parts[0], sizeof hash);
    CHECK(test, disk_fails_until_a_file_goes(&operations));
    operations.remove = live_remove_and_die;
    CHECK_EQ_U64(test, media_drop(&mediakit_store, hash), MEDIA_OK);
    CHECK(test, simfs_revive(&mediakit_fs) && mediakit_store.uncounted);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 2, PART), MEDIA_OK);
    CHECK(test, uses(0, 0) && !mediakit_store.uncounted);
    mediakit_store.uncounted = true;
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_OK);
    CHECK(test, !mediakit_store.uncounted);
}

static void t_a_clear_lists_once_on_success_and_failure(ctest_t *test) {
    CHECK(test, start_capped(CAP, 0));
    CHECK_EQ_U64(test, stored_whole(1, PART, 1), MEDIA_OK);
    space_tap = (simfs_tap){.fail_lists = true};
    mediakit_store.config.files = simfs_tap_port(&space_tap, mediakit_files());
    CHECK_EQ_U64(test, media_clear(&mediakit_store), MEDIA_DISK);
    CHECK_EQ_U64(test, space_tap.lists, 1);
    CHECK(test, mediakit_store.uncounted);
    space_tap.lists = 0;
    space_tap.fail_lists = false;
    CHECK_EQ_U64(test, media_clear(&mediakit_store), MEDIA_OK);
    CHECK_EQ_U64(test, space_tap.lists, 1);
    CHECK(test, uses(0, 0) && !mediakit_store.uncounted);
}

static void fill_hash(uint32_t seed, unsigned char *hash) {
    mediakit_fill(mediakit_body, PART, seed);
    mediakit_digest(mediakit_body, PART, hash);
}

static bool step_counted(media_outcome outcome) {
    return outcome != MEDIA_REFUSED && count_matches_or_unsure();
}

static void run_reap_sweep_clear(ctest_t *test, const unsigned char *reaped) {
    media_reap reap;
    media_index index = {.context = reaped, .known = is_the_one};
    uint32_t open = 4;
    media_reap_begin(&reap);
    CHECK(test, step_counted(media_reap_step(&mediakit_store, &reap, &index)));
    CHECK(test, step_counted(media_sweep(&mediakit_store, &open, 1)));
    CHECK(test, step_counted(media_clear(&mediakit_store)));
}

static void stage_two(ctest_t *test) {
    if (media_admit(&mediakit_store, 4, PART) == MEDIA_OK) CHECK(test, part(4, 0, PART, 4) != MEDIA_REFUSED);
    if (media_admit(&mediakit_store, 5, PART) == MEDIA_OK) CHECK(test, part(5, 0, PART, 5) != MEDIA_REFUSED);
}

static void run_cycle_ops(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    CHECK(test, step_counted(stored_whole(1, PART, 1)));
    CHECK(test, step_counted(stored_whole(2, PART, 2)));
    CHECK(test, step_counted(stored_whole(3, PART, 3)));
    stage_two(test);
    fill_hash(1, hash);
    CHECK(test, step_counted(media_drop(&mediakit_store, hash)));
    fill_hash(2, hash);
    run_reap_sweep_clear(test, hash);
}

static void check_cycle_end(ctest_t *test, uint32_t target) {
    if (target != 0) CHECK(test, space_tap.hit);
    space_tap.fail_at = 0;
    if (mediakit_store.ready) CHECK(test, media_sure(&mediakit_store) == MEDIA_OK && count_matches_or_unsure());
}

static uint32_t run_fault_cycle(ctest_t *test, uint32_t target, bool after) {
    media_store_config config;
    CHECK(test, start_capped(6 * PART, 0));
    install_hooks(after, false, target);
    config = mediakit_store.config;
    CHECK(test, media_store_init(&mediakit_store, &config) || target != 0);
    if (mediakit_store.ready) {
        CHECK(test, count_matches_or_unsure());
        run_cycle_ops(test);
    }
    check_cycle_end(test, target);
    return space_tap.seen;
}

static void t_every_file_operation_failure_keeps_count_or_unsure(ctest_t *test) {
    uint32_t total = run_fault_cycle(test, 0, false);
    CHECK(test, total > 0 && mediakit_count().finals == 0 && mediakit_count().stagings == 0);
    for (uint32_t target = 1; target <= total; target++) {
        CHECK(test, run_fault_cycle(test, target, false) >= target);
        CHECK(test, run_fault_cycle(test, target, true) >= target);
    }
}

CTEST_SUITE("media_space", {"the_cap_counts_files_and_open_uploads", t_the_cap_counts_files_and_open_uploads},
            {"a_full_store_keeps_no_byte_of_a_refused_upload", t_a_full_store_keeps_no_byte_of_a_refused_upload},
            {"a_part_past_the_admitted_bytes_is_refused", t_a_part_past_the_admitted_bytes_is_refused},
            {"the_floor_leaves_room_for_both_copies", t_the_floor_leaves_room_for_both_copies},
            {"sixteen_uploads_may_be_open", t_sixteen_uploads_may_be_open},
            {"an_admission_needs_an_upload_and_1_to_64_mib", t_an_admission_needs_an_upload_and_1_to_64_mib},
            {"the_same_content_counts_once_and_a_start_counts_again",
             t_the_same_content_counts_once_and_a_start_counts_again},
            {"a_dropped_file_gives_its_room_back", t_a_dropped_file_gives_its_room_back},
            {"a_drop_that_fails_keeps_the_count", t_a_drop_that_fails_keeps_the_count},
            {"a_file_whose_size_cannot_be_read_goes_and_all_is_counted_again",
             t_a_file_whose_size_cannot_be_read_goes_and_all_is_counted_again},
            {"a_count_that_cannot_be_taken_again_is_taken_with_the_next_drop", t_a_count_that_cannot_be_taken_again_is_taken_with_the_next_drop},
            {"a_file_that_went_although_the_disk_said_no_is_not_counted", t_a_file_that_went_although_the_disk_said_no_is_not_counted},
            {"a_clear_removes_every_file_of_the_store_and_no_other",
             t_a_clear_removes_every_file_of_the_store_and_no_other},
            {"orphans_are_counted_and_kept", t_orphans_are_counted_and_kept},
            {"a_failed_dir_fsync_on_keep_recounts_before_admit", t_a_failed_dir_fsync_on_keep_recounts_before_admit},
            {"dropping_a_file_kept_past_dir_fsync_keeps_live_count", t_dropping_a_file_kept_past_dir_fsync_keeps_live_count},
            {"replacing_a_larger_damaged_file_never_wraps_count", t_replacing_a_larger_damaged_file_never_wraps_count},
            {"admit_keep_done_and_sweep_recount_after_failed_recount", t_admit_keep_done_and_sweep_recount_after_failed_recount},
            {"a_clear_lists_once_on_success_and_failure", t_a_clear_lists_once_on_success_and_failure},
            {"every_file_operation_failure_keeps_count_or_unsure", t_every_file_operation_failure_keeps_count_or_unsure})
