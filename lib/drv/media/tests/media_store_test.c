#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

static unsigned char expected[MEDIA_PART_BYTES_MAX + 1];

static bool init_with(size_t part_bytes) {
    media_store_config config = {.files = mediakit_files(), .reserve_bytes = 0, .cap_bytes = MEDIAKIT_CAP_BYTES, .part_bytes = part_bytes};
    return media_store_init(&mediakit_store, &config);
}

static bool init_without(uint32_t entry) {
    static ports_kfs_ops_t ops;
    media_store_config config = {.files = mediakit_files(), .reserve_bytes = 0, .cap_bytes = MEDIAKIT_CAP_BYTES, .part_bytes = 16};
    ops = *config.files.ops;
    if (entry == 0) ops.read_all = NULL;
    if (entry == 1) ops.read_at = NULL;
    if (entry == 2) ops.replace = NULL;
    if (entry == 3) ops.list = NULL;
    if (entry == 4) ops.remove = NULL;
    if (entry == 5) ops.free_bytes = NULL;
    config.files.ops = &ops;
    return media_store_init(&mediakit_store, &config);
}

static uint64_t free_now(void) {
    uint64_t free_bytes = 0;
    if (simfs_free_bytes(&mediakit_fs, &free_bytes) != PORTS_KFS_OK) return 0;
    return free_bytes;
}

static void t_a_part_size_runs_from_1_to_1048576(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    CHECK(test, init_with(1));
    CHECK(test, init_with(1048576));
    CHECK(test, !init_with(1048577));
    CHECK(test, !init_with(0));
    CHECK_EQ_U64(test, MEDIA_PART_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, MEDIA_PARTS_MAX, 64);
    CHECK_EQ_U64(test, MEDIA_TOTAL_BYTES_MAX, 67108864);
    CHECK_EQ_U64(test, MEDIA_HEAD_BYTES_MAX, 8192);
    CHECK_EQ_U64(test, MEDIA_JSON_BYTES_MAX, 512);
}

static void t_a_port_with_a_missing_entry_or_no_config_is_refused(ctest_t *test) {
    media_store_config config = {.files = {.ops = NULL, .ctx = NULL}, .reserve_bytes = 0, .cap_bytes = MEDIAKIT_CAP_BYTES, .part_bytes = 16};
    CHECK(test, mediakit_start(16, 0));
    for (uint32_t entry = 0; entry < 6; entry++) CHECK(test, !init_without(entry));
    CHECK(test, init_without(6));
    CHECK(test, !media_store_init(&mediakit_store, NULL));
    CHECK(test, !media_store_init(NULL, &config));
    CHECK(test, !media_store_init(&mediakit_store, &config));
}

static void t_a_store_not_started_refuses_everything(ctest_t *test) {
    size_t bytes = 7;
    CHECK(test, mediakit_start(16, 0));
    CHECK(test, !init_with(0));
    CHECK_EQ_U64(test, mediakit_write(1, 0, 4, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_done(&mediakit_store, 1, 1, &mediakit_stored), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_sweep(&mediakit_store, NULL, 0), MEDIA_REFUSED);
    CHECK(test, !media_part_read(&mediakit_store, expected, &mediakit_window, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
}

static void t_a_part_is_staged_whole_under_a_name_of_its_numbers(ctest_t *test) {
    uint16_t mode = 0;
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(0xA1B2C3D4u, 63, 16, 5), MEDIA_OK);
    mediakit_fill(expected, 16, 5);
    CHECK(test, mediakit_holds(core_str_from_cstr("part-a1b2c3d4-3f"), expected, 16));
    CHECK(test, simfs_mode(&mediakit_fs, core_str_from_cstr("part-a1b2c3d4-3f"), &mode));
    CHECK_EQ_U64(test, mode, 0600);
    CHECK_EQ_U64(test, mediakit_count().stagings, 1);
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
}

static void t_a_part_is_written_again_whole(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(9, 0, 16, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(9, 0, 3, 2), MEDIA_OK);
    mediakit_fill(expected, 3, 2);
    CHECK(test, mediakit_holds(mediakit_staging_name(9, 0), expected, 3));
}

static void t_part_bytes_run_from_1_to_the_configured_size(ctest_t *test) {
    CHECK(test, mediakit_start(1048576, 0));
    CHECK_EQ_U64(test, mediakit_write(1, 0, 1048576, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(1, 1, 1048577, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, mediakit_write(1, 2, 1, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(1, 3, 0, 1), MEDIA_REFUSED);
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(1, 0, 16, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(1, 0, 17, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_part_write(&mediakit_store, (media_part_id){.upload = 1, .part = 0}, NULL, 4), MEDIA_REFUSED);
    CHECK_EQ_U64(test, media_part_write(NULL, (media_part_id){.upload = 1, .part = 0}, mediakit_body, 4), MEDIA_REFUSED);
    CHECK_EQ_U64(test, mediakit_count().stagings, 1);
}

static void t_uploads_run_from_1_and_parts_to_63(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    CHECK_EQ_U64(test, mediakit_write(0, 0, 4, 1), MEDIA_REFUSED);
    CHECK_EQ_U64(test, mediakit_write(1, 0, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(4294967295u, 0, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(2, 63, 4, 1), MEDIA_OK);
    CHECK_EQ_U64(test, mediakit_write(2, 64, 4, 1), MEDIA_REFUSED);
    CHECK(test, mediakit_staging_exists(4294967295u, 0));
    CHECK(test, mediakit_staging_exists(2, 63));
    CHECK_EQ_U64(test, mediakit_count().stagings, 3);
}

static void t_a_write_needs_its_bytes_above_the_reserve(ctest_t *test) {
    uint64_t free_bytes;
    CHECK(test, mediakit_start(16, 0));
    free_bytes = free_now();
    CHECK(test, mediakit_start(16, free_bytes - 10));
    CHECK_EQ_U64(test, mediakit_write(3, 0, 11, 1), MEDIA_NO_ROOM);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, mediakit_write(3, 0, 10, 1), MEDIA_OK);
    CHECK(test, mediakit_start(16, free_bytes + 1));
    CHECK_EQ_U64(test, mediakit_write(3, 0, 1, 1), MEDIA_NO_ROOM);
    CHECK(test, mediakit_start(16, free_bytes));
    CHECK_EQ_U64(test, mediakit_write(3, 0, 1, 1), MEDIA_NO_ROOM);
}

static void t_a_full_or_failing_disk_is_reported(ctest_t *test) {
    CHECK(test, mediakit_start(16, 0));
    CHECK(test, mediakit_fault(SIMFS_FAULT_NO_SPACE, 0));
    CHECK_EQ_U64(test, mediakit_write(3, 0, 8, 1), MEDIA_NO_ROOM);
    CHECK(test, mediakit_start(16, 0));
    CHECK(test, mediakit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_U64(test, mediakit_write(3, 0, 8, 1), MEDIA_DISK);
    CHECK(test, mediakit_fault(SIMFS_FAULT_RENAME_IO, 1));
    CHECK_EQ_U64(test, mediakit_write(3, 0, 8, 1), MEDIA_DISK);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, mediakit_write(3, 0, 8, 1), MEDIA_OK);
}

static void t_outcome_numbers_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MEDIA_OK, 0);
    CHECK_EQ_U64(test, MEDIA_REFUSED, 1);
    CHECK_EQ_U64(test, MEDIA_INCOMPLETE, 2);
    CHECK_EQ_U64(test, MEDIA_NO_ROOM, 3);
    CHECK_EQ_U64(test, MEDIA_DISK, 4);
    CHECK_EQ_U64(test, MEDIA_FULL, 5);
    CHECK_EQ_U64(test, MEDIA_BUSY, 6);
}

CTEST_SUITE("media_store",
            {"a_part_size_runs_from_1_to_1048576", t_a_part_size_runs_from_1_to_1048576},
            {"a_port_with_a_missing_entry_or_no_config_is_refused", t_a_port_with_a_missing_entry_or_no_config_is_refused},
            {"a_store_not_started_refuses_everything", t_a_store_not_started_refuses_everything},
            {"a_part_is_staged_whole_under_a_name_of_its_numbers", t_a_part_is_staged_whole_under_a_name_of_its_numbers},
            {"a_part_is_written_again_whole", t_a_part_is_written_again_whole},
            {"part_bytes_run_from_1_to_the_configured_size", t_part_bytes_run_from_1_to_the_configured_size},
            {"uploads_run_from_1_and_parts_to_63", t_uploads_run_from_1_and_parts_to_63},
            {"a_write_needs_its_bytes_above_the_reserve", t_a_write_needs_its_bytes_above_the_reserve},
            {"a_full_or_failing_disk_is_reported", t_a_full_or_failing_disk_is_reported},
            {"outcome_numbers_are_pinned", t_outcome_numbers_are_pinned})
