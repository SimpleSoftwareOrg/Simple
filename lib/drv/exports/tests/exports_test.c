#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"

enum { STREAM = 40, LEN = 300, OTHER_CASE = 9, SECOND_LEN = 200 };

static void expect_files(ctest_t *test, uint32_t files) {
    desk_census census = desk_count();
    CHECK_EQ_U64(test, census.files, files);
    CHECK_EQ_U64(test, census.stagings, 0);
    CHECK_EQ_U64(test, census.unsound, 0);
}

static void begin(ctest_t *test) {
    desk_reset();
    CHECK(test, desk_start());
}

static void expect_failure(ctest_t *test, uint8_t outcome) {
    static const uint8_t no_hash[EXPORT_HASH_BYTES] = {0};
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK_EQ_U64(test, desk.failed, 1);
    CHECK_EQ_U64(test, desk.last.outcome, outcome);
    CHECK_EQ_U64(test, desk.last.stream, STREAM);
    CHECK_EQ_U64(test, desk.last.bytes, 0);
    CHECK_EQ_MEM(test, desk.last.hash, sizeof desk.last.hash, no_hash, sizeof no_hash);
}

static void t_an_export_is_made_stored_and_answered(ctest_t *test) {
    uint8_t hash[EXPORT_HASH_BYTES];
    begin(test);
    CHECK(test, desk_export(STREAM, DESK_CASE));
    desk_hash(DESK_CASE, LEN, hash);
    CHECK_EQ_U64(test, desk_made, 1);
    CHECK_EQ_U64(test, desk_asked.case_id, DESK_CASE);
    CHECK_EQ_U64(test, desk_asked.editor, DESK_EDITOR);
    CHECK_EQ_U64(test, desk.written, 1);
    CHECK_EQ_U64(test, desk.waiting, 0);
    CHECK_EQ_U64(test, desk.last.starts, evhost_starts(&desk_host));
    CHECK_EQ_U64(test, desk.last.stream, STREAM);
    CHECK_EQ_U64(test, desk.last.bytes, LEN);
    CHECK_EQ_MEM(test, desk.last.hash, sizeof desk.last.hash, hash, sizeof hash);
    CHECK(test, desk_holds(hash, DESK_CASE, LEN));
    expect_files(test, 1);
}

static void t_the_text_is_wiped_after_the_write(ctest_t *test) {
    begin(test);
    CHECK(test, desk_export(STREAM, DESK_CASE));
    for (uint32_t index = 0; index < LEN; index++) CHECK_EQ_U64(test, desk_driver.text[index], 0);
}

static void t_a_case_that_is_gone_writes_nothing(ctest_t *test) {
    begin(test);
    CHECK(test, desk_export(STREAM, DESK_LOST_CASE));
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_NO_CASE);
    expect_files(test, 0);
}

static void t_the_largest_export_fits_and_one_byte_more_does_not(ctest_t *test) {
    begin(test);
    desk_len = EXPORT_BYTES_LIMIT;
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK_EQ_U64(test, desk.last.bytes, EXPORT_BYTES_LIMIT);
    CHECK(test, desk_holds(desk.last.hash, DESK_CASE, EXPORT_BYTES_LIMIT));
    begin(test);
    desk_told = EXPORT_BYTES_LIMIT + 1;
    expect_failure(test, EXPORT_TOO_BIG);
    expect_files(test, 0);
}

static void t_a_source_without_an_export_is_a_failure(ctest_t *test) {
    begin(test);
    desk_len = 0;
    expect_failure(test, EXPORT_DISK);
    begin(test);
    desk_outcome = EXPORT_TOO_BIG;
    expect_failure(test, EXPORT_TOO_BIG);
    begin(test);
    desk_outcome = EXPORT_DISK + 1;
    expect_failure(test, EXPORT_DISK);
    expect_files(test, 0);
}

static void t_the_cap_counts_every_export(ctest_t *test) {
    desk_reset();
    desk_cap = LEN + SECOND_LEN;
    CHECK(test, desk_start());
    CHECK(test, desk_export(STREAM, DESK_CASE));
    desk_len = SECOND_LEN + 1;
    CHECK(test, desk_export(STREAM + 1, OTHER_CASE));
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_FULL);
    expect_files(test, 1);
    desk_len = SECOND_LEN;
    CHECK(test, desk_export(STREAM + 2, OTHER_CASE));
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_OK);
    expect_files(test, 2);
}

static void t_the_floor_of_the_disk_is_kept(ctest_t *test) {
    ports_kfs_t files;
    uint64_t free_bytes = 0;
    begin(test);
    files = simfs_port(&desk_files);
    CHECK(test, files.ops->free_bytes(files.ctx, &free_bytes) == PORTS_KFS_OK);
    desk_store.config.reserve_bytes = free_bytes - 2 * LEN + 1;
    expect_failure(test, EXPORT_NO_ROOM);
    expect_files(test, 0);
    desk_store.config.reserve_bytes = free_bytes - 2 * LEN;
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_OK);
}

static void t_a_drop_removes_the_file_and_can_be_repeated(ctest_t *test) {
    uint8_t hash[EXPORT_HASH_BYTES];
    begin(test);
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK(test, desk_export(STREAM, OTHER_CASE));
    desk_hash(DESK_CASE, LEN, hash);
    CHECK(test, desk_erase(hash));
    CHECK(test, !desk_holds(hash, DESK_CASE, LEN));
    expect_files(test, 1);
    CHECK(test, desk_erase(hash));
    expect_files(test, 1);
    CHECK_EQ_U64(test, desk_store.used.bytes, LEN);
}

static void t_the_same_export_again_is_one_file(ctest_t *test) {
    begin(test);
    CHECK(test, desk_export(STREAM, DESK_CASE));
    CHECK(test, desk_export(STREAM + 1, DESK_CASE));
    CHECK_EQ_U64(test, desk.written, 2);
    expect_files(test, 1);
}

static const char LEFT_OVER[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";

static void expect_disk_answer(ctest_t *test) {
    const uint8_t hash[EXPORT_HASH_BYTES] = {1};
    CHECK(test, desk_start());
    CHECK(test, desk_export(1, DESK_CASE));
    CHECK_EQ_U64(test, desk.waiting, 0);
    CHECK_EQ_U64(test, desk.failed, 1);
    CHECK_EQ_U64(test, desk.last.outcome, EXPORT_DISK);
    CHECK_EQ_U64(test, desk_made, 0);
    CHECK(test, desk_erase(hash));
}

static void t_a_directory_that_cannot_be_read_is_answered_with_disk(ctest_t *test) {
    desk_reset();
    CHECK(test, desk_fault(SIMFS_FAULT_DIE, 1));
    CHECK(test, simfs_append_sync(&desk_files, core_str_from_cstr("last"), "x", 1) != PORTS_KFS_OK);
    expect_disk_answer(test);
}

static void t_a_directory_that_cannot_be_emptied_is_answered_with_disk(ctest_t *test) {
    desk_reset();
    CHECK_EQ_U64(test, simfs_append_sync(&desk_files, core_str_from_cstr(LEFT_OVER), "x", 1), PORTS_KFS_OK);
    CHECK(test, desk_fault(SIMFS_FAULT_DIE, 1));
    expect_disk_answer(test);
}

CTEST_SUITE("exports",
            {"an_export_is_made_stored_and_answered", t_an_export_is_made_stored_and_answered},
            {"the_text_is_wiped_after_the_write", t_the_text_is_wiped_after_the_write},
            {"a_case_that_is_gone_writes_nothing", t_a_case_that_is_gone_writes_nothing},
            {"the_largest_export_fits_and_one_byte_more_does_not", t_the_largest_export_fits_and_one_byte_more_does_not},
            {"a_source_without_an_export_is_a_failure", t_a_source_without_an_export_is_a_failure},
            {"the_cap_counts_every_export", t_the_cap_counts_every_export},
            {"the_floor_of_the_disk_is_kept", t_the_floor_of_the_disk_is_kept},
            {"a_drop_removes_the_file_and_can_be_repeated", t_a_drop_removes_the_file_and_can_be_repeated},
            {"the_same_export_again_is_one_file", t_the_same_export_again_is_one_file},
            {"a_directory_that_cannot_be_read_is_answered_with_disk", t_a_directory_that_cannot_be_read_is_answered_with_disk},
            {"a_directory_that_cannot_be_emptied_is_answered_with_disk", t_a_directory_that_cannot_be_emptied_is_answered_with_disk})
