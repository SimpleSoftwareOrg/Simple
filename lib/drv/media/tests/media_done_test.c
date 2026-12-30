#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

enum { PART = MEDIAKIT_SMALL_PART, LAST = 5, UPLOAD = 41 };

static unsigned char whole[MEDIA_PARTS_MAX * PART + MEDIA_PART_BYTES_MAX + 1];
static const unsigned char JPEG_START[] = {0xFF, 0xD8, 0xFF, 0xE1};

static size_t staged(uint32_t upload, uint32_t count, size_t last, uint32_t seed) {
    size_t part_bytes = mediakit_store.config.part_bytes;
    size_t total = 0;
    for (uint32_t part = 0; part < count; part++) {
        size_t len = part + 1u < count ? part_bytes : last;
        mediakit_fill(whole + total, len, seed + part);
        if (mediakit_write(upload, part, len, seed + part) != MEDIA_OK) return 0;
        total += len;
    }
    return total;
}

static bool parts_kept(const media_stored *stored, size_t total) {
    size_t part_bytes = mediakit_store.config.part_bytes;
    unsigned char hash[MEDIA_HASH_BYTES];
    for (uint32_t part = 0; part < stored->part_count; part++) {
        size_t len = part + 1u < stored->part_count ? part_bytes : total - part * part_bytes;
        mediakit_digest(whole + part * part_bytes, len, hash);
        if (memcmp(hash, stored->parts[part], MEDIA_HASH_BYTES) != 0) return false;
        if (!mediakit_final_holds(hash, whole + part * part_bytes, len)) return false;
    }
    mediakit_digest(whole, total, hash);
    return memcmp(hash, stored->whole, MEDIA_HASH_BYTES) == 0;
}

static void t_an_upload_is_stored_by_part_hashes(ctest_t *test) {
    size_t total;
    CHECK(test, mediakit_start(PART, 0));
    total = staged(UPLOAD, 3, LAST, 7);
    CHECK_EQ_U64(test, total, 2 * PART + LAST);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 3, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_stored.bytes, total);
    CHECK_EQ_U64(test, mediakit_stored.part_count, 3);
    CHECK(test, !mediakit_stored.staging_left);
    CHECK(test, parts_kept(&mediakit_stored, total));
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, mediakit_count().finals, 3);
    CHECK_EQ_U64(test, mediakit_count().unsound, 0);
}

static void t_the_type_is_sniffed_from_part_zero(ctest_t *test) {
    CHECK(test, mediakit_start(PART, 0));
    memcpy(mediakit_body, JPEG_START, sizeof JPEG_START);
    mediakit_let(2);
    CHECK_EQ_U64(test, media_part_write(&mediakit_store, (media_part_id){.upload = 2, .part = 0}, mediakit_body, PART), MEDIA_OK);
    memcpy(mediakit_body, JPEG_START, sizeof JPEG_START);
    mediakit_body[0] = 0;
    mediakit_let(3);
    CHECK_EQ_U64(test, media_part_write(&mediakit_store, (media_part_id){.upload = 3, .part = 0}, mediakit_body, PART), MEDIA_OK);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 2, 1, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_stored.type, MEDIA_TYPE_JPEG);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 3, 1, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_stored.type, MEDIA_TYPE_UNKNOWN);
}

static void t_full_size_parts_of_1048576_bytes_are_stored(ctest_t *test) {
    size_t total;
    CHECK(test, mediakit_start(MEDIA_PART_BYTES_MAX, 0));
    total = staged(UPLOAD, 2, 1, 3);
    CHECK_EQ_U64(test, total, 1048577);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored), MEDIA_OK);
    CHECK(test, parts_kept(&mediakit_stored, total));
    CHECK(test, mediakit_start(MEDIA_PART_BYTES_MAX, 0));
    total = staged(UPLOAD, 1, MEDIA_PART_BYTES_MAX, 4);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 1, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_stored.bytes, 1048576);
}

static void t_sixty_four_parts_are_the_most(ctest_t *test) {
    size_t total;
    CHECK(test, mediakit_start(PART, 0));
    total = staged(UPLOAD, 64, PART, 11);
    CHECK_EQ_U64(test, total, 64 * PART);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 65, &mediakit_stored), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 64, &mediakit_stored), MEDIA_OK);
    CHECK(test, parts_kept(&mediakit_stored, total));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 0, &mediakit_stored), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 0, 1, &mediakit_stored), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 1, NULL), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_done(NULL, UPLOAD, 1, &mediakit_stored), MEDIA_REFUSED);
}

static void t_a_missing_or_misfit_part_is_incomplete_and_writes_nothing(ctest_t *test) {
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 3, LAST, 1), 2 * PART + LAST);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 4, &mediakit_stored), MEDIA_INCOMPLETE);
    CHECK_EQ_U64(test, mediakit_write(UPLOAD, 1, PART - 1, 1), MEDIA_OK);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 3, &mediakit_stored), MEDIA_INCOMPLETE);
    CHECK_EQ_U64(test, mediakit_stored.bytes, 0);
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
    CHECK_EQ_U64(test, mediakit_count().stagings, 3);
    CHECK(test, mediakit_put_file(mediakit_staging_name(UPLOAD, 1), whole, PART + 1));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 3, &mediakit_stored), MEDIA_INCOMPLETE);
    CHECK(test, mediakit_put_file(mediakit_staging_name(UPLOAD, 1), whole, PART));
    CHECK(test, mediakit_put_file(mediakit_staging_name(UPLOAD, 2), whole, 0));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 3, &mediakit_stored), MEDIA_INCOMPLETE);
    CHECK(test, mediakit_put_file(mediakit_staging_name(UPLOAD, 2), whole, PART + 1));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 3, &mediakit_stored), MEDIA_INCOMPLETE);
    CHECK(test, mediakit_put_file(mediakit_staging_name(UPLOAD, 2), whole, PART));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 3, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_stored.bytes, 3 * PART);
}

static void t_parts_past_the_count_are_left_for_the_sweep(ctest_t *test) {
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 3, PART, 1), 3 * PART);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_stored.bytes, 2 * PART);
    CHECK(test, mediakit_staging_exists(UPLOAD, 2));
    CHECK(test, !mediakit_staging_exists(UPLOAD, 1));
}

static void t_the_same_content_again_writes_no_final(ctest_t *test) {
    uint64_t steps;
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(1, 2, LAST, 9), PART + LAST);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 1, 2, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, staged(2, 2, LAST, 9), PART + LAST);
    steps = simfs_steps(&mediakit_fs);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 2, 2, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, simfs_steps(&mediakit_fs) - steps, 4);
    CHECK(test, parts_kept(&mediakit_stored, PART + LAST));
    CHECK_EQ_U64(test, mediakit_count().finals, 2);
}

static void t_a_damaged_final_is_written_again(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    unsigned char damaged[PART];
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 1, PART, 4), PART);
    mediakit_digest(whole, PART, hash);
    memcpy(damaged, whole, PART);
    damaged[PART - 1] = damaged[PART - 1] == 0 ? 1 : 0;
    CHECK(test, mediakit_put_file(mediakit_hash_name(hash), damaged, PART));
    CHECK_EQ_U64(test, mediakit_count().unsound, 1);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 1, &mediakit_stored), MEDIA_OK);
    CHECK(test, mediakit_final_holds(hash, whole, PART));
    CHECK_EQ_U64(test, staged(UPLOAD, 1, PART, 4), PART);
    CHECK(test, mediakit_put_file(mediakit_hash_name(hash), whole, PART - 1));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 1, &mediakit_stored), MEDIA_OK);
    CHECK(test, mediakit_final_holds(hash, whole, PART));
    CHECK_EQ_U64(test, mediakit_count().unsound, 0);
}

static void t_no_room_for_a_final_keeps_the_staging(ctest_t *test) {
    uint64_t free_bytes = 0;
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 2, LAST, 4), PART + LAST);
    CHECK_EQ_U64(test, simfs_free_bytes(&mediakit_fs, &free_bytes), PORTS_KFS_OK);
    mediakit_store.config.reserve_bytes = free_bytes - PART + 1;
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored), MEDIA_NO_ROOM);
    CHECK_EQ_U64(test, mediakit_stored.bytes, 0);
    CHECK_EQ_U64(test, mediakit_stored.part_count, 0);
    CHECK_EQ_U64(test, mediakit_count().stagings, 2);
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
    mediakit_store.config.reserve_bytes = free_bytes - PART;
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored), MEDIA_NO_ROOM);
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    mediakit_store.config.reserve_bytes = free_bytes - PART - LAST;
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored), MEDIA_OK);
    CHECK(test, parts_kept(&mediakit_stored, PART + LAST));
}

static void t_a_failing_disk_at_done_is_reported(ctest_t *test) {
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 2, LAST, 4), PART + LAST);
    CHECK(test, mediakit_fault(SIMFS_FAULT_FSYNC_IO, 3));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored), MEDIA_DISK);
    CHECK_EQ_U64(test, mediakit_stored.part_count, 0);
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    CHECK(test, mediakit_fault(SIMFS_FAULT_FSYNC_IO, 4));
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 2, &mediakit_stored), MEDIA_OK);
    CHECK(test, mediakit_stored.staging_left);
    CHECK_EQ_U64(test, mediakit_count().stagings, 1);
    CHECK(test, mediakit_fault(SIMFS_FAULT_NO_SPACE, 0));
    CHECK_EQ_U64(test, staged(7, 1, LAST, 4), 0);
}

static void t_a_part_is_read_only_when_its_bytes_hash_to_the_name(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    size_t bytes = 0;
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 1, LAST, 6), LAST);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 1, &mediakit_stored), MEDIA_OK);
    CHECK(test, media_part_read(&mediakit_store, mediakit_stored.parts[0], &mediakit_window, &bytes));
    CHECK_EQ_MEM(test, mediakit_window.bytes, bytes, whole, LAST);
    memcpy(hash, mediakit_stored.parts[0], MEDIA_HASH_BYTES);
    CHECK(test, mediakit_put_file(mediakit_hash_name(hash), whole, LAST - 1));
    CHECK(test, !media_part_read(&mediakit_store, hash, &mediakit_window, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    whole[LAST] = 1;
    CHECK(test, mediakit_put_file(mediakit_hash_name(hash), whole, LAST + 1));
    CHECK(test, !media_part_read(&mediakit_store, hash, &mediakit_window, &bytes));
    hash[0] = hash[0] == 0 ? 1 : 0;
    CHECK(test, !media_part_read(&mediakit_store, hash, &mediakit_window, &bytes));
}

static void t_a_read_with_a_missing_argument_is_refused(ctest_t *test) {
    size_t bytes = 3;
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 1, LAST, 6), LAST);
    CHECK_EQ_U64(test, media_done(&mediakit_store, UPLOAD, 1, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, media_part_read(&mediakit_store, mediakit_stored.parts[0], &mediakit_window, &bytes), true);
    CHECK_EQ_U64(test, media_part_read(&mediakit_store, NULL, &mediakit_window, &bytes), false);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, media_part_read(&mediakit_store, mediakit_stored.parts[0], NULL, &bytes), false);
    CHECK_EQ_U64(test, media_part_read(&mediakit_store, mediakit_stored.parts[0], &mediakit_window, NULL), false);
    CHECK_EQ_U64(test, media_part_read(NULL, mediakit_stored.parts[0], &mediakit_window, &bytes), false);
    mediakit_store.ready = false;
    CHECK_EQ_U64(test, media_part_read(&mediakit_store, mediakit_stored.parts[0], &mediakit_window, &bytes), false);
}

static void t_a_file_above_the_window_is_not_read(ctest_t *test) {
    unsigned char hash[MEDIA_HASH_BYTES];
    size_t bytes = 9;
    CHECK(test, mediakit_start(PART, 0));
    mediakit_fill(whole, MEDIA_PART_BYTES_MAX + 1, 3);
    mediakit_digest(whole, MEDIA_PART_BYTES_MAX + 1, hash);
    CHECK(test, mediakit_put_file(mediakit_hash_name(hash), whole, MEDIA_PART_BYTES_MAX + 1));
    CHECK(test, !media_part_read(&mediakit_store, hash, &mediakit_window, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    mediakit_digest(whole, MEDIA_PART_BYTES_MAX, hash);
    CHECK(test, mediakit_put_file(mediakit_hash_name(hash), whole, MEDIA_PART_BYTES_MAX));
    CHECK(test, media_part_read(&mediakit_store, hash, &mediakit_window, &bytes));
    CHECK_EQ_U64(test, bytes, 1048576);
}

static void t_a_step_stores_one_part_or_removes_one_file(ctest_t *test) {
    media_finish finish = {.upload = UPLOAD, .count = 3};
    CHECK(test, mediakit_start(MEDIAKIT_SMALL_PART, 0));
    for (uint32_t part = 0; part < 3; part++) CHECK_EQ_U64(test, mediakit_write(UPLOAD, part, MEDIAKIT_SMALL_PART, part), MEDIA_OK);
    CHECK_EQ_U64(test, media_finish_begin(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
    for (uint32_t step = 1; step <= 6; step++) {
        CHECK(test, !media_finish_ended(&finish));
        CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
        CHECK_EQ_U64(test, mediakit_count().finals, step < 3 ? step : 3);
        CHECK_EQ_U64(test, mediakit_count().stagings, step < 3 ? 3 : 6 - step);
        CHECK_EQ_U64(test, mediakit_stored.part_count, step < 3 ? 0 : 3);
    }
    CHECK(test, media_finish_ended(&finish));
    CHECK_EQ_U64(test, mediakit_stored.bytes, 3 * MEDIAKIT_SMALL_PART);
    CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
}

static void t_a_part_lost_between_steps_ends_the_upload(ctest_t *test) {
    media_finish finish = {.upload = UPLOAD, .count = 2};
    CHECK(test, mediakit_start(MEDIAKIT_SMALL_PART, 0));
    CHECK_EQ_U64(test, mediakit_write(UPLOAD, 0, MEDIAKIT_SMALL_PART, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(UPLOAD, 1, MEDIAKIT_SMALL_PART, 2), MEDIA_OK);
    CHECK_EQ_U64(test, media_finish_begin(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, simfs_remove(&mediakit_fs, mediakit_staging_name(UPLOAD, 1)), PORTS_KFS_OK);
    CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_INCOMPLETE);
    CHECK_EQ_U64(test, mediakit_stored.type, MEDIA_TYPE_UNKNOWN);
    CHECK_EQ_U64(test, mediakit_stored.part_count, 0);
}

static simfs_tap done_tap;

static void t_a_dir_fsync_failure_in_step_marks_part_to_drop(ctest_t *test) {
    media_finish finish = {.upload = UPLOAD, .count = 2};
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 2, LAST, 7), PART + LAST);
    done_tap = (simfs_tap){.fail_kind = SIMFS_TAP_REPLACE, .fail_at = 2, .name_len = 64, .after = true};
    mediakit_store.config.files = simfs_tap_port(&done_tap, mediakit_files());
    CHECK_EQ_U64(test, media_finish_begin(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_DISK);
    CHECK(test, mediakit_store.uncounted && finish.stored == 2 && (mediakit_stored.added & 2u) != 0);
}

static void t_a_stat_error_on_an_existing_final_does_not_double_count(ctest_t *test) {
    CHECK(test, mediakit_start(PART, 0));
    mediakit_store.config.cap_bytes = 2 * PART;
    CHECK_EQ_U64(test, staged(1, 1, PART, 5), PART);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 1, 1, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, staged(2, 1, PART, 5), PART);
    done_tap = (simfs_tap){.fail_kind = SIMFS_TAP_READ_ALL, .fail_at = 1, .name_len = 64, .probe_only = true};
    mediakit_store.config.files = simfs_tap_port(&done_tap, mediakit_files());
    CHECK_EQ_U64(test, media_done(&mediakit_store, 2, 1, &mediakit_stored), MEDIA_DISK);
    CHECK(test, mediakit_store.uncounted);
    media_release(&mediakit_store, 2);
    CHECK_EQ_U64(test, media_admit(&mediakit_store, 3, PART), MEDIA_OK);
    CHECK(test, mediakit_store.used.bytes == PART && mediakit_store.used.files == 1);
}

static ports_kfs_err_t free_then_full(void *context, uint64_t *free_bytes) {
    ports_kfs_err_t err = simfs_free_bytes(&mediakit_fs, free_bytes);
    (void)context;
    return err == PORTS_KFS_OK && mediakit_fault(SIMFS_FAULT_NO_SPACE, 0) ? PORTS_KFS_OK : PORTS_KFS_E_IO;
}

static void t_no_space_on_replace_does_not_mark_part_added(ctest_t *test) {
    static ports_kfs_ops_t operations;
    ports_kfs_t base;
    media_finish finish = {.upload = UPLOAD, .count = 1};
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 1, LAST, 7), LAST);
    operations = *mediakit_files().ops;
    operations.free_bytes = free_then_full;
    base = mediakit_files();
    base.ops = &operations;
    done_tap = (simfs_tap){.fail_kind = SIMFS_TAP_REPLACE, .fail_at = 1, .name_len = 64, .after = true};
    mediakit_store.config.files = simfs_tap_port(&done_tap, base);
    CHECK_EQ_U64(test, media_finish_begin(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_NO_ROOM);
    CHECK(test, done_tap.hit);
    CHECK_EQ_U64(test, mediakit_stored.added, 0);
    CHECK_EQ_U64(test, finish.stored, 0);
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
}

static ports_kfs_err_t replace_then_no_space(void *context, core_str_t name, const void *bytes, size_t len, uint16_t mode) {
    ports_kfs_t files = mediakit_files();
    ports_kfs_err_t err = files.ops->replace(files.ctx, name, bytes, len, mode);
    (void)context;
    if (err != PORTS_KFS_OK) return err;
    return name.len == 64 ? PORTS_KFS_E_NO_SPACE : PORTS_KFS_OK;
}

static void t_no_space_after_rename_marks_part_added_and_uncounted(ctest_t *test) {
    static ports_kfs_ops_t operations;
    media_finish finish = {.upload = UPLOAD, .count = 1};
    CHECK(test, mediakit_start(PART, 0));
    CHECK_EQ_U64(test, staged(UPLOAD, 1, LAST, 7), LAST);
    operations = *mediakit_files().ops;
    operations.replace = replace_then_no_space;
    mediakit_store.config.files.ops = &operations;
    CHECK_EQ_U64(test, media_finish_begin(&mediakit_store, &finish, &mediakit_stored), MEDIA_OK);
    CHECK_EQ_U64(test, media_finish_step(&mediakit_store, &finish, &mediakit_stored), MEDIA_NO_ROOM);
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    CHECK_EQ_U64(test, mediakit_stored.added, 1);
    CHECK_EQ_U64(test, finish.stored, 1);
    CHECK(test, mediakit_store.uncounted);
    mediakit_store.config.files = mediakit_files();
    CHECK_EQ_U64(test, media_sure(&mediakit_store), MEDIA_OK);
    CHECK(test, !mediakit_store.uncounted && mediakit_store.used.files == 1 && mediakit_store.used.bytes == LAST);
}

CTEST_SUITE("media_done",
            {"an_upload_is_stored_by_part_hashes", t_an_upload_is_stored_by_part_hashes},
            {"the_type_is_sniffed_from_part_zero", t_the_type_is_sniffed_from_part_zero},
            {"full_size_parts_of_1048576_bytes_are_stored", t_full_size_parts_of_1048576_bytes_are_stored},
            {"sixty_four_parts_are_the_most", t_sixty_four_parts_are_the_most},
            {"a_missing_or_misfit_part_is_incomplete_and_writes_nothing", t_a_missing_or_misfit_part_is_incomplete_and_writes_nothing},
            {"parts_past_the_count_are_left_for_the_sweep", t_parts_past_the_count_are_left_for_the_sweep},
            {"the_same_content_again_writes_no_final", t_the_same_content_again_writes_no_final},
            {"a_damaged_final_is_written_again", t_a_damaged_final_is_written_again},
            {"no_room_for_a_final_keeps_the_staging", t_no_room_for_a_final_keeps_the_staging},
            {"a_failing_disk_at_done_is_reported", t_a_failing_disk_at_done_is_reported},
            {"a_part_is_read_only_when_its_bytes_hash_to_the_name", t_a_part_is_read_only_when_its_bytes_hash_to_the_name},
            {"a_read_with_a_missing_argument_is_refused", t_a_read_with_a_missing_argument_is_refused},
            {"a_file_above_the_window_is_not_read", t_a_file_above_the_window_is_not_read},
            {"a_step_stores_one_part_or_removes_one_file", t_a_step_stores_one_part_or_removes_one_file},
            {"a_part_lost_between_steps_ends_the_upload", t_a_part_lost_between_steps_ends_the_upload},
            {"a_dir_fsync_failure_in_step_marks_part_to_drop", t_a_dir_fsync_failure_in_step_marks_part_to_drop},
            {"a_stat_error_on_an_existing_final_does_not_double_count", t_a_stat_error_on_an_existing_final_does_not_double_count},
            {"no_space_on_replace_does_not_mark_part_added", t_no_space_on_replace_does_not_mark_part_added},
            {"no_space_after_rename_marks_part_added_and_uncounted", t_no_space_after_rename_marks_part_added_and_uncounted})
